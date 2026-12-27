// Peel recorder: hardware JPEG encoding on a worker thread, written to AVI with the game sound.
// Licensed under GPLv2 or any later version.
//
// Threads
//   main  : rec_slot_acquire() -> the GPU copies the frame into that slot -> rec_slot_submit()
//           rec_audio() with exactly what goes to the speaker
//   worker: waits for the copy (dma-buf sync), converts to YUV in the encoder's buffer,
//           lets the RK3568 JPEG unit (hantro, V4L2 mem2mem) compress it, writes the AVI.
// The main thread never waits: when every slot is busy the frame is skipped, and the AVI
// keeps time by repeating the previous picture (an empty chunk) instead.
//
// Define REC_FAKE_ENCODER before including to replace the V4L2 unit with a callback (PC tests).
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <spawn.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <linux/dma-buf.h>
#include <linux/videodev2.h>
#include "rec-avi.h"

#define REC_SLOTS 3
#define REC_FPS 30
#define REC_RATE 48000
#define REC_AUDIO_RING (REC_RATE * 2)   // stereo frames, 2 seconds
#define REC_CLOSE_LIMIT 60              // seconds to close the files while a watchdog is armed

struct rec_slot {
    int dma_fd;               // -1: plain memory (tests)
    const uint8_t *map;       // XRGB8888, top row first
    int stride;
    _Atomic int state;        // 0 free, 1 being filled by the GPU, 2 submitted, 3 worker reading
    double t;                 // capture time (seconds, monotonic)
};

static struct {
    _Atomic int on;
    int w, h, quality;
    char prefix[512];         // "<dir>/<name>"; parts become <prefix>.avi, <prefix>-2.avi, ...
    int part;
    struct avi avi;
    struct rec_slot slot[REC_SLOTS];
    pthread_t thr; pthread_mutex_t mx; pthread_cond_t cv; int stop;
    // audio ring (single producer: the audio thread, single consumer: the worker)
    int16_t ring[REC_AUDIO_RING * 2]; _Atomic uint32_t a_head, a_tail;
    // timing
    double t0, paused_at, paused_total; _Atomic int paused;
    uint64_t written;         // video frames in all parts
    // results for the menu / log
    _Atomic uint32_t encoded, skipped, repeated, audio_dropped;
    double enc_ms_total;
    char err[160];
    // scratch
    uint8_t *row;
    uint8_t *last_jpeg; size_t last_len, last_cap;
} rec = {.mx = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER};

static double rec_now(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return ts.tv_sec + ts.tv_nsec * 1e-9; }
static void rec_fail(const char *fmt, const char *arg) { snprintf(rec.err, sizeof rec.err, fmt, arg ? arg : ""); }

// ------------------------------------------------------------------ colour conversion
// JPEG (JFIF) expects full-range BT.601 YCbCr.
static inline uint8_t rec_y(int r, int g, int b) { return (uint8_t)((77 * r + 150 * g + 29 * b + 128) >> 8); }
static inline uint8_t rec_cb(int r, int g, int b) { int v = ((-43 * r - 85 * g + 128 * b + 128) >> 8) + 128; return v < 0 ? 0 : v > 255 ? 255 : v; }
static inline uint8_t rec_cr(int r, int g, int b) { int v = ((128 * r - 107 * g - 21 * b + 128) >> 8) + 128; return v < 0 ? 0 : v > 255 ? 255 : v; }

// XRGB8888 rows (bytes B,G,R,X) to packed YUYV.
static void rec_to_yuyv(const uint8_t *src, int stride, int w, int h, uint8_t *dst, int dst_bpl, uint8_t *row) {
    for (int y = 0; y < h; y++) {
        memcpy(row, src + (size_t)y * stride, (size_t)w * 4);     // one wide read from uncached memory
        uint8_t *d = dst + (size_t)y * dst_bpl;
        for (int x = 0; x + 1 < w; x += 2) {
            const uint8_t *p = row + x * 4, *q = p + 4;
            int r = (p[2] + q[2] + 1) >> 1, g = (p[1] + q[1] + 1) >> 1, b = (p[0] + q[0] + 1) >> 1;
            d[0] = rec_y(p[2], p[1], p[0]); d[1] = rec_cb(r, g, b);
            d[2] = rec_y(q[2], q[1], q[0]); d[3] = rec_cr(r, g, b);
            d += 4;
        }
    }
}

// XRGB8888 to NV12 (Y plane, then interleaved CbCr at half size in both directions).
static void rec_to_nv12(const uint8_t *src, int stride, int w, int h, uint8_t *yp, int ybpl, uint8_t *uv, int uvbpl, uint8_t *row) {
    for (int y = 0; y + 1 < h; y += 2) {
        memcpy(row, src + (size_t)y * stride, (size_t)w * 4);
        memcpy(row + (size_t)w * 4, src + (size_t)(y + 1) * stride, (size_t)w * 4);
        const uint8_t *a = row, *b = row + (size_t)w * 4;
        uint8_t *y0 = yp + (size_t)y * ybpl, *y1 = y0 + ybpl, *c = uv + (size_t)(y / 2) * uvbpl;
        for (int x = 0; x + 1 < w; x += 2) {
            const uint8_t *p = a + x * 4, *q = b + x * 4;
            y0[x] = rec_y(p[2], p[1], p[0]); y0[x + 1] = rec_y(p[6], p[5], p[4]);
            y1[x] = rec_y(q[2], q[1], q[0]); y1[x + 1] = rec_y(q[6], q[5], q[4]);
            int r = (p[2] + p[6] + q[2] + q[6] + 2) >> 2, g = (p[1] + p[5] + q[1] + q[5] + 2) >> 2, bl = (p[0] + p[4] + q[0] + q[4] + 2) >> 2;
            c[x] = rec_cb(r, g, bl); c[x + 1] = rec_cr(r, g, bl);
        }
    }
}

// ------------------------------------------------------------------ encoder
#ifdef REC_FAKE_ENCODER
// Tests: the callback receives YUYV and returns JPEG bytes.
static int (*rec_fake_encode)(const uint8_t *yuyv, int w, int h, const uint8_t **jpeg, size_t *len);
static uint8_t *rec_fake_buf;
static int rec_enc_open(int w, int h, int q) { (void)q; rec_fake_buf = malloc((size_t)w * h * 2); return rec_fake_buf ? 0 : -1; }
static void rec_enc_close(void) { free(rec_fake_buf); rec_fake_buf = NULL; }
static int rec_enc_frame(const struct rec_slot *s, const uint8_t **jpeg, size_t *len) {
    rec_to_yuyv(s->map, s->stride, rec.w, rec.h, rec_fake_buf, rec.w * 2, rec.row);
    return rec_fake_encode(rec_fake_buf, rec.w, rec.h, jpeg, len);
}
#else
static struct {
    int fd; uint32_t raw; int planes;
    void *out[2]; size_t out_len[2]; int bpl[2];
    void *cap; size_t cap_len;
} enc = {.fd = -1};

static int rec_xioctl(int fd, unsigned long req, void *arg) {
    int r; do r = ioctl(fd, req, arg); while (r < 0 && errno == EINTR);
    return r;
}

// A V4L2 node of the hantro driver that turns raw pictures into JPEG.
static int rec_enc_find(void) {
    for (int i = 0; i < 32; i++) {
        char p[32]; snprintf(p, sizeof p, "/dev/video%d", i);
        int fd = open(p, O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        struct v4l2_capability cap = {0};
        int ok = rec_xioctl(fd, VIDIOC_QUERYCAP, &cap) == 0 && strstr((const char *)cap.driver, "hantro") &&
                 ((cap.device_caps ? cap.device_caps : cap.capabilities) & V4L2_CAP_VIDEO_M2M_MPLANE);
        if (ok) {
            ok = 0;
            struct v4l2_fmtdesc fd_ = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE};
            for (fd_.index = 0; rec_xioctl(fd, VIDIOC_ENUM_FMT, &fd_) == 0; fd_.index++)
                if (fd_.pixelformat == V4L2_PIX_FMT_JPEG) { ok = 1; break; }
        }
        if (ok) return fd;
        close(fd);
    }
    return -1;
}

// The driver ships with the system but is not loaded at boot. Loading it is reversible
// (rmmod hantro_vpu) and changes no file. posix_spawn, not fork: with strict overcommit the
// kernel refuses to duplicate the emulator's address space, while spawn shares it until exec.
static int rec_load_driver(void) {
    extern char **environ;
    posix_spawn_file_actions_t fa; posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    char *argv[] = {"modprobe", "hantro-vpu", NULL};
    pid_t pid;
    int e = posix_spawn(&pid, "/sbin/modprobe", &fa, NULL, argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    if (e) return -1;
    int st = 0; while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 0 : -1;
}

static void rec_enc_close(void) {
    if (enc.fd < 0) return;
    int t = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE; rec_xioctl(enc.fd, VIDIOC_STREAMOFF, &t);
    t = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE; rec_xioctl(enc.fd, VIDIOC_STREAMOFF, &t);
    for (int i = 0; i < 2; i++) if (enc.out[i]) munmap(enc.out[i], enc.out_len[i]);
    if (enc.cap) munmap(enc.cap, enc.cap_len);
    struct v4l2_requestbuffers rb = {.count = 0, .memory = V4L2_MEMORY_MMAP, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE};
    rec_xioctl(enc.fd, VIDIOC_REQBUFS, &rb);
    rb.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE; rb.count = 0; rec_xioctl(enc.fd, VIDIOC_REQBUFS, &rb);
    close(enc.fd);
    memset(&enc, 0, sizeof enc); enc.fd = -1;
}

static int rec_enc_open(int w, int h, int quality) {
    int fd = rec_enc_find();
    if (fd < 0) {
        if (rec_load_driver()) { rec_fail("JPEG unit driver could not be loaded%s", NULL); return -1; }
        for (int i = 0; i < 20 && fd < 0; i++) { usleep(100000); fd = rec_enc_find(); }
        if (fd < 0) { rec_fail("JPEG unit not found%s", NULL); return -1; }
    }
    enc.fd = fd;
    // Coded side first: the driver derives the raw formats from it.
    struct v4l2_format cf = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE};
    cf.fmt.pix_mp.width = w; cf.fmt.pix_mp.height = h; cf.fmt.pix_mp.pixelformat = V4L2_PIX_FMT_JPEG;
    cf.fmt.pix_mp.num_planes = 1;
    if (rec_xioctl(fd, VIDIOC_S_FMT, &cf)) { rec_fail("JPEG format refused: %s", strerror(errno)); goto fail; }
    // Raw side: packed YUYV if offered (one plane, simplest), otherwise NV12.
    uint32_t pick = 0;
    struct v4l2_fmtdesc d = {.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE};
    for (d.index = 0; rec_xioctl(fd, VIDIOC_ENUM_FMT, &d) == 0; d.index++) {
        if (d.pixelformat == V4L2_PIX_FMT_YUYV) { pick = d.pixelformat; break; }
        if (!pick && (d.pixelformat == V4L2_PIX_FMT_NV12M || d.pixelformat == V4L2_PIX_FMT_NV12)) pick = d.pixelformat;
    }
    if (!pick) { rec_fail("no usable picture format%s", NULL); goto fail; }
    struct v4l2_format of = {.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE};
    of.fmt.pix_mp.width = w; of.fmt.pix_mp.height = h; of.fmt.pix_mp.pixelformat = pick;
    if (rec_xioctl(fd, VIDIOC_S_FMT, &of)) { rec_fail("picture format refused: %s", strerror(errno)); goto fail; }
    if ((int)of.fmt.pix_mp.width != w || (int)of.fmt.pix_mp.height != h) { rec_fail("JPEG unit changed the size%s", NULL); goto fail; }
    enc.raw = pick; enc.planes = of.fmt.pix_mp.num_planes;
    for (int i = 0; i < enc.planes && i < 2; i++) enc.bpl[i] = of.fmt.pix_mp.plane_fmt[i].bytesperline;
    struct v4l2_control qc = {.id = V4L2_CID_JPEG_COMPRESSION_QUALITY, .value = quality};
    rec_xioctl(fd, VIDIOC_S_CTRL, &qc);   // keep the driver default when refused
    // One buffer on each side: the worker encodes one picture at a time.
    struct v4l2_requestbuffers rb = {.count = 1, .memory = V4L2_MEMORY_MMAP, .type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE};
    if (rec_xioctl(fd, VIDIOC_REQBUFS, &rb) || !rb.count) { rec_fail("no picture buffer: %s", strerror(errno)); goto fail; }
    struct v4l2_plane pl[VIDEO_MAX_PLANES];
    struct v4l2_buffer b = {.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_MMAP, .index = 0, .m.planes = pl, .length = VIDEO_MAX_PLANES};
    memset(pl, 0, sizeof pl);
    if (rec_xioctl(fd, VIDIOC_QUERYBUF, &b)) { rec_fail("picture buffer query: %s", strerror(errno)); goto fail; }
    for (unsigned i = 0; i < b.length && i < 2; i++) {
        enc.out_len[i] = pl[i].length;
        enc.out[i] = mmap(NULL, pl[i].length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, pl[i].m.mem_offset);
        if (enc.out[i] == MAP_FAILED) { enc.out[i] = NULL; rec_fail("picture buffer map: %s", strerror(errno)); goto fail; }
    }
    rb = (struct v4l2_requestbuffers){.count = 1, .memory = V4L2_MEMORY_MMAP, .type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE};
    if (rec_xioctl(fd, VIDIOC_REQBUFS, &rb) || !rb.count) { rec_fail("no JPEG buffer: %s", strerror(errno)); goto fail; }
    memset(pl, 0, sizeof pl);
    b = (struct v4l2_buffer){.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP, .index = 0, .m.planes = pl, .length = VIDEO_MAX_PLANES};
    if (rec_xioctl(fd, VIDIOC_QUERYBUF, &b)) { rec_fail("JPEG buffer query: %s", strerror(errno)); goto fail; }
    enc.cap_len = pl[0].length;
    enc.cap = mmap(NULL, pl[0].length, PROT_READ, MAP_SHARED, fd, pl[0].m.mem_offset);
    if (enc.cap == MAP_FAILED) { enc.cap = NULL; rec_fail("JPEG buffer map: %s", strerror(errno)); goto fail; }
    int t = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE;
    if (rec_xioctl(fd, VIDIOC_STREAMON, &t)) { rec_fail("start: %s", strerror(errno)); goto fail; }
    t = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE;
    if (rec_xioctl(fd, VIDIOC_STREAMON, &t)) { rec_fail("start: %s", strerror(errno)); goto fail; }
    return 0;
fail:
    rec_enc_close();
    return -1;
}

static int rec_dq(enum v4l2_buf_type type, struct v4l2_buffer *b, struct v4l2_plane *pl) {
    *b = (struct v4l2_buffer){.type = type, .memory = V4L2_MEMORY_MMAP, .m.planes = pl, .length = VIDEO_MAX_PLANES};
    for (int tries = 0; tries < 50; tries++) {
        if (rec_xioctl(enc.fd, VIDIOC_DQBUF, b) == 0) return 0;
        if (errno != EAGAIN) return -1;
        struct pollfd p = {enc.fd, POLLIN | POLLOUT, 0};
        poll(&p, 1, 20);
    }
    errno = ETIMEDOUT;
    return -1;
}

static int rec_enc_frame(const struct rec_slot *s, const uint8_t **jpeg, size_t *len) {
    struct v4l2_plane pl[VIDEO_MAX_PLANES]; memset(pl, 0, sizeof pl);
    if (enc.raw == V4L2_PIX_FMT_YUYV) {
        rec_to_yuyv(s->map, s->stride, rec.w, rec.h, enc.out[0], enc.bpl[0], rec.row);
        pl[0].bytesused = enc.bpl[0] * rec.h;
    } else if (enc.planes >= 2) {
        rec_to_nv12(s->map, s->stride, rec.w, rec.h, enc.out[0], enc.bpl[0], enc.out[1], enc.bpl[1], rec.row);
        pl[0].bytesused = enc.bpl[0] * rec.h; pl[1].bytesused = enc.bpl[1] * rec.h / 2;
    } else {    // NV12 in one plane: chroma right after the luma
        uint8_t *y = enc.out[0];
        rec_to_nv12(s->map, s->stride, rec.w, rec.h, y, enc.bpl[0], y + (size_t)enc.bpl[0] * rec.h, enc.bpl[0], rec.row);
        pl[0].bytesused = enc.bpl[0] * rec.h * 3 / 2;
    }
    struct v4l2_buffer b = {.type = V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, .memory = V4L2_MEMORY_MMAP, .index = 0,
                            .m.planes = pl, .length = (unsigned)(enc.planes ? enc.planes : 1)};
    for (unsigned i = 0; i < b.length; i++) pl[i].length = enc.out_len[i];
    if (rec_xioctl(enc.fd, VIDIOC_QBUF, &b)) { rec_fail("queue picture: %s", strerror(errno)); return -1; }
    struct v4l2_plane cp[VIDEO_MAX_PLANES]; memset(cp, 0, sizeof cp);
    cp[0].length = enc.cap_len;
    struct v4l2_buffer c = {.type = V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, .memory = V4L2_MEMORY_MMAP, .index = 0, .m.planes = cp, .length = 1};
    if (rec_xioctl(enc.fd, VIDIOC_QBUF, &c)) { rec_fail("queue JPEG: %s", strerror(errno)); return -1; }
    struct v4l2_buffer done; struct v4l2_plane dp[VIDEO_MAX_PLANES];
    if (rec_dq(V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE, &done, dp)) { rec_fail("JPEG not returned: %s", strerror(errno)); return -1; }
    size_t n = dp[0].bytesused - dp[0].data_offset;
    struct v4l2_buffer back; struct v4l2_plane bp[VIDEO_MAX_PLANES];
    if (rec_dq(V4L2_BUF_TYPE_VIDEO_OUTPUT_MPLANE, &back, bp)) { rec_fail("picture not returned: %s", strerror(errno)); return -1; }
    if (done.flags & V4L2_BUF_FLAG_ERROR || n < 4) { rec_fail("JPEG unit reported an error%s", NULL); return -1; }
    *jpeg = (const uint8_t *)enc.cap + dp[0].data_offset; *len = n;
    return 0;
}
#endif

// ------------------------------------------------------------------ worker
static int rec_next_part(void) {
    char p[600];
    if (rec.part == 0) snprintf(p, sizeof p, "%s.avi", rec.prefix);
    else snprintf(p, sizeof p, "%s-%d.avi", rec.prefix, rec.part + 1);
    rec.part++;
    if (avi_open(&rec.avi, p, rec.w, rec.h, REC_FPS, REC_RATE)) { rec_fail("cannot create recording%s", NULL); return -1; }
    return 0;
}

static int rec_put(const char *id, const void *d, uint32_t n, int key) {
    if (avi_full(&rec.avi, n)) {
        if (avi_close(&rec.avi) || rec_next_part()) return -1;
    }
    if (avi_chunk(&rec.avi, id, d, n, key)) { rec_fail("disk full or write error%s", NULL); return -1; }
    return 0;
}

static int rec_drain_audio(void) {
    uint32_t tail = atomic_load_explicit(&rec.a_tail, memory_order_relaxed);
    uint32_t head = atomic_load_explicit(&rec.a_head, memory_order_acquire);
    while (head != tail) {
        uint32_t at = tail % REC_AUDIO_RING;
        uint32_t n = head - tail; if (n > REC_AUDIO_RING - at) n = REC_AUDIO_RING - at;
        if (rec_put("01wb", rec.ring + 2 * at, n * 4, 1)) return -1;
        tail += n;
        atomic_store_explicit(&rec.a_tail, tail, memory_order_release);
    }
    return 0;
}

static int rec_take(void) {
    // Newest submitted slot; older submitted ones are released unused.
    int best = -1;
    for (int i = 0; i < REC_SLOTS; i++)
        if (atomic_load(&rec.slot[i].state) == 2 && (best < 0 || rec.slot[i].t > rec.slot[best].t)) best = i;
    if (best < 0) return -1;
    for (int i = 0; i < REC_SLOTS; i++)
        if (i != best && atomic_load(&rec.slot[i].state) == 2) { atomic_store(&rec.slot[i].state, 0); atomic_fetch_add(&rec.skipped, 1); }
    atomic_store(&rec.slot[best].state, 3);
    return best;
}

static void *rec_worker(void *arg) {
    (void)arg;
    pthread_mutex_lock(&rec.mx);
    while (!rec.stop) {
        int i = rec_take();
        if (i < 0) {
            struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
            ts.tv_nsec += 100 * 1000000; if (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
            pthread_cond_timedwait(&rec.cv, &rec.mx, &ts);
            // Write without the lock: the game thread takes it on every frame, and a slow
            // card or the end of a part must not hold the game.
            int paused = rec.paused;
            pthread_mutex_unlock(&rec.mx);
            int bad = !paused && rec_drain_audio();
            pthread_mutex_lock(&rec.mx);
            if (bad) rec.stop = 2;
            continue;
        }
        struct rec_slot *s = &rec.slot[i];
        double t = s->t - rec.t0 - rec.paused_total;
        pthread_mutex_unlock(&rec.mx);

        // Wait for the GPU copy and read it.
        struct dma_buf_sync sy = {DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ};
        if (s->dma_fd >= 0) while (ioctl(s->dma_fd, DMA_BUF_IOCTL_SYNC, &sy) < 0 && errno == EINTR) {}
        const uint8_t *jpeg = NULL; size_t len = 0;
        double e0 = rec_now();
        int bad = rec_enc_frame(s, &jpeg, &len);
        double e1 = rec_now();
        if (s->dma_fd >= 0) { sy.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ; ioctl(s->dma_fd, DMA_BUF_IOCTL_SYNC, &sy); }
        atomic_store(&s->state, 0);

        if (!bad) {
            // Keep a copy: the encoder buffer is reused.
            if (len > rec.last_cap) { free(rec.last_jpeg); rec.last_cap = len + len / 2; rec.last_jpeg = malloc(rec.last_cap); }
            if (!rec.last_jpeg) bad = 1; else { memcpy(rec.last_jpeg, jpeg, len); rec.last_len = len; }
        }
        // The picture belongs at frame t*fps. Game frames arrive with some jitter, so up to
        // one frame of drift is accepted either way; a longer gap is filled with empty
        // chunks (= repeat the previous picture), and a picture more than one frame early
        // is dropped. Sound and picture stay within one frame (33 ms) of each other.
        uint64_t want = t <= 0 ? 0 : (uint64_t)llround(t * REC_FPS);
        if (!bad) {
            while (rec.written + 1 < want && !bad) { bad = rec_put("00dc", NULL, 0, 0); rec.written++; atomic_fetch_add(&rec.repeated, 1); }
            if (!bad && rec.written <= want + 1) {
                bad = rec_put("00dc", rec.last_jpeg, (uint32_t)rec.last_len, 1);
                rec.written++;
                atomic_fetch_add(&rec.encoded, 1);
                rec.enc_ms_total += (e1 - e0) * 1000;
            } else if (!bad) atomic_fetch_add(&rec.skipped, 1);     // ahead of the clock: drop
        }
        if (!bad) bad = rec_drain_audio();
        pthread_mutex_lock(&rec.mx);
        if (bad) { rec.stop = 2; break; }       // the error text is in rec.err
    }
    pthread_mutex_unlock(&rec.mx);
    return NULL;
}

// ------------------------------------------------------------------ API
// prefix: "<dir>/<name>" without extension. The caller sets up rec.slot[i].dma_fd/map/stride
// before calling. Returns 0, or -1 with the reason in rec.err.
static int rec_start(const char *prefix, int w, int h, int quality) {
    if (rec.on) return 0;
    rec.err[0] = 0;
    if ((w & 15) || (h & 15) || w <= 0 || h <= 0) { rec_fail("size must be a multiple of 16%s", NULL); return -1; }
    snprintf(rec.prefix, sizeof rec.prefix, "%s", prefix);
    rec.w = w; rec.h = h; rec.quality = quality; rec.part = 0; rec.written = 0;
    rec.encoded = rec.skipped = rec.repeated = rec.audio_dropped = 0; rec.enc_ms_total = 0;
    rec.a_head = rec.a_tail = 0; rec.paused = 0; rec.paused_total = 0;
    for (int i = 0; i < REC_SLOTS; i++) atomic_store(&rec.slot[i].state, 0);
    rec.row = malloc((size_t)w * 8);
    if (!rec.row) { rec_fail("out of memory%s", NULL); return -1; }
    if (rec_enc_open(w, h, quality)) { free(rec.row); rec.row = NULL; return -1; }
    if (rec_next_part()) { rec_enc_close(); free(rec.row); rec.row = NULL; return -1; }
    rec.stop = 0; rec.t0 = rec_now();
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 128 * 1024);
    int e = pthread_create(&rec.thr, &at, rec_worker, NULL);
    pthread_attr_destroy(&at);
    if (e) { avi_close(&rec.avi); rec_enc_close(); free(rec.row); rec.row = NULL; rec_fail("thread%s", NULL); return -1; }
    rec.on = 1;
    return 0;
}

// Returns 0 when the files were closed cleanly.
static int rec_stop(void) {
    if (!rec.on) return 0;
    // On exit the caller's watchdog (alarm) is short. Writing the index and syncing a
    // large part can take longer, and ending the process here would lose the index and
    // skip the core's own cleanup. Give the close its own limit, then restore the rest.
    unsigned watchdog = alarm(0);
    if (watchdog) alarm(REC_CLOSE_LIMIT);
    pthread_mutex_lock(&rec.mx); int failed = rec.stop == 2; rec.stop = 1; pthread_cond_signal(&rec.cv); pthread_mutex_unlock(&rec.mx);
    pthread_join(rec.thr, NULL);
    failed |= rec.stop == 2;
    if (!failed && rec_drain_audio()) failed=1;
    int bad = avi_close(&rec.avi) || failed;
    rec_enc_close();
    free(rec.row); rec.row = NULL;
    free(rec.last_jpeg); rec.last_jpeg = NULL; rec.last_len = rec.last_cap = 0;
    rec.on = 0;
    if (watchdog) alarm(watchdog);
    return bad ? -1 : 0;
}

// 1 while recording; 0 after rec_stop or when the worker stopped on an error (see rec.err).
static int rec_running(void) {
    if (!rec.on) return 0;
    pthread_mutex_lock(&rec.mx); int ok = rec.stop != 2; pthread_mutex_unlock(&rec.mx);
    return ok;
}

// Main thread: a free slot for the next picture, or -1 (skip this one).
static int rec_slot_acquire(void) {
    if (!rec.on || rec.paused) return -1;
    for (int i = 0; i < REC_SLOTS; i++) {
        int z = 0;
        if (atomic_compare_exchange_strong(&rec.slot[i].state, &z, 1)) return i;
    }
    atomic_fetch_add(&rec.skipped, 1);
    return -1;
}

// Main thread: the GPU work filling slot i has been flushed.
static void rec_slot_submit(int i, double t) {
    rec.slot[i].t = t;
    atomic_store(&rec.slot[i].state, 2);
    pthread_mutex_lock(&rec.mx); pthread_cond_signal(&rec.cv); pthread_mutex_unlock(&rec.mx);
}

// Audio thread: what was just written to the speaker (stereo frames at 48 kHz).
static void rec_audio(const int16_t *s, int n) {
    if (!rec.on || rec.paused || n <= 0) return;
    uint32_t head = atomic_load_explicit(&rec.a_head, memory_order_relaxed);
    uint32_t tail = atomic_load_explicit(&rec.a_tail, memory_order_acquire);
    uint32_t room = REC_AUDIO_RING - (head - tail);
    if ((uint32_t)n > room) { atomic_fetch_add(&rec.audio_dropped, n - room); n = (int)room; }
    for (int k = 0; k < n;) {
        uint32_t at = (head + k) % REC_AUDIO_RING;
        int c = n - k; if ((uint32_t)c > REC_AUDIO_RING - at) c = REC_AUDIO_RING - at;
        memcpy(rec.ring + 2 * at, s + 2 * k, (size_t)c * 4);
        k += c;
    }
    atomic_store_explicit(&rec.a_head, head + n, memory_order_release);
}

// Menu open/close: the clock stops while paused, so the video has no frozen stretch.
static void rec_pause(int on) {
    if (!rec.on || rec.paused == on) return;
    pthread_mutex_lock(&rec.mx);
    if (on) rec.paused_at = rec_now(); else rec.paused_total += rec_now() - rec.paused_at;
    rec.paused = on;
    pthread_mutex_unlock(&rec.mx);
}
