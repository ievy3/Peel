// Peel recorder, frontend side: copy the game frame into small linear buffers on the GPU and
// hand them to the worker in rec-core.h. Included by peel.c after buf_make(); uses its GL, GBM
// and notice helpers. Costs on the main thread: one scaled blit every other frame.
// Licensed under GPLv2 or any later version.
#pragma once
#include "rec-core.h"

static struct { void *bo, *img; unsigned tex, fbo; int fd; void *map; size_t len; } recb[REC_SLOTS];
static int rec_w, rec_h, rec_pending = -1;
static double rec_due;

static void rec_gl_free(void) {
    for (int i = 0; i < REC_SLOTS; i++) {
        if (!recb[i].bo) continue;
        if (recb[i].map) munmap(recb[i].map, recb[i].len);
        if (recb[i].fd >= 0) close(recb[i].fd);
        if (recb[i].fbo) glDeleteFramebuffers(1, &recb[i].fbo);
        if (recb[i].tex) glDeleteTextures(1, &recb[i].tex);
        if (recb[i].img) eglDestroyImageKHR(egl_dpy, recb[i].img);
        gbm_bo_destroy(recb[i].bo);
        memset(&recb[i], 0, sizeof recb[i]); recb[i].fd = -1;
    }
}

// Output size: the core picture scaled to 480 rows (the console's 1x), width rounded to the
// JPEG unit's 16-pixel grid. The usual layout gives 400 x 480.
static int rec_gl_allocate(void) {
    const char *step = "";
    rec_h = 480;
    rec_w = (int)((double)FW * rec_h / FH + 8) & ~15;
    if (rec_w < 96) rec_w = 96;
    for (int i = 0; i < REC_SLOTS; i++) {
        recb[i].fd = -1;
        recb[i].bo = gbm_bo_create(gbm, rec_w, rec_h, DRM_FORMAT_XRGB8888, 1 /*SCANOUT*/ | 4 /*RENDERING*/ | 16 /*LINEAR*/);   // same kind as the game buffers
        if (!recb[i].bo) { step = "gbm"; goto fail; }
        uint32_t hd = gbm_bo_get_handle(recb[i].bo).u32;
        int stride = (int)gbm_bo_get_stride(recb[i].bo);
        recb[i].len = (size_t)stride * rec_h;
        if (drmPrimeHandleToFD(drm_fd, hd, DRM_CLOEXEC, &recb[i].fd)) { step = "export"; goto fail; }
        recb[i].map = mmap(NULL, recb[i].len, PROT_READ, MAP_SHARED, recb[i].fd, 0);
        if (recb[i].map == MAP_FAILED) { recb[i].map = NULL; step = "mmap"; goto fail; }
        recb[i].img = eglCreateImageKHR(egl_dpy, NULL, 0x30B0 /*EGL_NATIVE_PIXMAP_KHR*/, recb[i].bo, NULL);
        if (!recb[i].img) { step = "eglimage"; goto fail; }
        glGenTextures(1, &recb[i].tex); glBindTexture(0x0DE1, recb[i].tex);
        glEGLImageTargetTexture2DOES(0x0DE1, recb[i].img);
        glGenFramebuffers(1, &recb[i].fbo); glBindFramebuffer(0x8D40, recb[i].fbo);
        glFramebufferTexture2D(0x8D40, 0x8CE0, 0x0DE1, recb[i].tex, 0);
        unsigned st = glCheckFramebufferStatus(0x8D40);
        glBindFramebuffer(0x8D40, 0); glBindTexture(0x0DE1, 0);
        if (st != 0x8CD5) { step = "fbo"; goto fail; }
        rec.slot[i].dma_fd = recb[i].fd; rec.slot[i].map = recb[i].map; rec.slot[i].stride = stride;
    }
    return 0;
fail:
    say("녹화: 복사용 버퍼를 만들지 못함 (%s: %s, %dx%d)", step, strerror(errno), rec_w, rec_h);
    rec_gl_free();
    return -1;
}

static int rec_gl_setup(void) {
    int read,draw,texture;
    glGetIntegerv(0x8CAA,&read); glGetIntegerv(0x8CA6,&draw);
    glGetIntegerv(0x8069,&texture);
    int rc=rec_gl_allocate();
    glBindFramebuffer(0x8CA8,read); glBindFramebuffer(0x8CA9,draw);
    glBindTexture(0x0DE1,texture);
    return rc;
}

static void rec_notice(const char *en, const char *ko, const char *zh, const char *zht) {
    notice_render(0, 0, 0, 0, pm_pick(notice_language(), en, ko, zh, zht));
}

// Start or stop. Files go to $PEEL_RECORDINGS (default /data/recordings) as
// Peel-<date>-<time>.avi; a long recording continues in -2.avi, -3.avi ...
static void rec_toggle(void) {
    if (rec.on) {
        int bad = rec_stop();
        say("녹화 끝: %s, 그림 %u, 반복 %u, 건너뜀 %u, 소리 잃음 %u, 평균 압축 %.1f ms, 파일 %d개%s%s",
            bad ? "오류" : "저장됨", rec.encoded, rec.repeated, rec.skipped, rec.audio_dropped,
            rec.encoded ? rec.enc_ms_total / rec.encoded : 0.0, rec.part, rec.err[0] ? " - " : "", rec.err);
        rec_gl_free(); rec_pending = -1;
        if (bad) rec_notice("Recording failed", "녹화 저장 실패", "录像保存失败", "錄影儲存失敗");
        else rec_notice("Recording saved", "녹화 저장됨", "录像已保存", "錄影已儲存");
        return;
    }
    // Off by default: starting needs PEEL_REC=1 (a running recording can always be stopped above)
    if (strcmp(envs("PEEL_REC", "0"), "1")) {
        say("녹화 기능 꺼짐 (PEEL_REC=1 로 켬)");
        rec_notice("Recording is turned off", "녹화 기능이 꺼져 있음", "录像功能已关闭", "錄影功能已關閉");
        return;
    }
    const char *dir = envs("PEEL_RECORDINGS", "/data/recordings");
    mkdir(dir, 0777);
    time_t tt = time(NULL); struct tm tm; localtime_r(&tt, &tm);
    char prefix[512];
    snprintf(prefix, sizeof prefix, "%s/%s-%04d%02d%02d-%02d%02d%02d", dir, "Peel",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
    if (rec_gl_setup() || rec_start(prefix, rec_w, rec_h, atoi(envs("PEEL_REC_QUALITY", "85")))) {
        say("녹화 시작 실패: %s", rec.err[0] ? rec.err : "버퍼");
        rec_gl_free();
        rec_notice("Recording unavailable", "녹화를 시작할 수 없음", "无法开始录像", "無法開始錄影");
        return;
    }
    rec_due = 0;
    say("Recording started (%dx%d, %d fps)", rec_w, rec_h, REC_FPS);
    rec_notice("Recording", "녹화 시작", "开始录像", "開始錄影");
}

// Main thread, after the core drew into bufs[b] and before the notice and FPS overlays.
static void rec_capture(int b) {
    if (!rec.on) return;
    double t = rec_now();
    if (!rec_running()) {                     // the worker stopped (disk full, encoder error)
        rec_toggle();
        return;
    }
    if (t < rec_due || rec_pending >= 0) return;
    rec_due = rec_due && t - rec_due < 1.0 / REC_FPS ? rec_due + 1.0 / REC_FPS : t + 1.0 / REC_FPS;
    int s = rec_slot_acquire();
    if (s < 0) return;
    int reader, writer; glGetIntegerv(0x8CAA, &reader); glGetIntegerv(0x8CA6, &writer);
    int scissor = glIsEnabled(0x0C11); if (scissor) glDisable(0x0C11);
    glBindFramebuffer(0x8CA8, bufs[b].fbo);
    glBindFramebuffer(0x8CA9, recb[s].fbo);
    // The core draws bottom-up; flip so the first row in memory is the top of the picture.
    glBlitFramebuffer(0, 0, FW, FH, 0, rec_h, rec_w, 0, 0x4000, 0x2601 /*LINEAR*/);
    glBindFramebuffer(0x8CA8, reader); glBindFramebuffer(0x8CA9, writer);
    if (scissor) glEnable(0x0C11);
    rec_pending = s; rec.slot[s].t = t;
}

// Main thread, right after glFlush(): the copy is on its way to the GPU, so the worker's
// dma-buf wait now covers it.
static void rec_flushed(void) {
    if (rec_pending < 0) return;
    rec_slot_submit(rec_pending, rec.slot[rec_pending].t);
    rec_pending = -1;
}
