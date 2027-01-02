// Peel v1 - RG DS Plus 용 독립 3DS 실행기 (RetroArch 없이 libretro 코어를 두 패널에 바로 띄운다)
//
//   peel <core.so> <game>
//
// 그림: 코어가 그리는 400x480(위 400x240 + 아래 320x240) 한 장을 GBM 버퍼에 직접 받고, 그 버퍼 하나를
//       두 패널의 DRM 플레인이 각자 잘라서(SRC) 패널 크기로 늘려(CRTC) 보여 준다. GPU 추가 패스 0, 복사 0.
// 속도: 페이지 플립(수직동기)으로 맞춘다. 화면 올리기는 작은 스레드가 맡아, 주사 때마다 "가장 새로 완성된 그림"을 올린다.
//       게임이 60Hz 보다 밀리면 에뮬레이션은 기다리지 않고 계속 돌고(게임 속도와 소리 유지), 화면은 올릴 수 있는 만큼만 올린다.
// 입력: evdev (패드는 잡지(grab) 않는다), 아래 패널 터치 -> 3DS 터치.
// 단축키 (BananaFront 와 같음): F+START 종료, F+X 또는 F 만 짧게 = 메뉴, F+R2 빨리 감기, F+SELECT 화면 저장, F+Y FPS 표시, F+L3(왼쪽 스틱 누르기) 화면 맞춤 바꾸기.
// 소리: ALSA "default" 48 kHz. 버퍼 채움에 맞춰 재생 속도를 ±1% 조절하고, 게임이 느려 소리가 모자라면 끊는 대신 조금 늘여 붙인다.
// 명령: 표준 입력으로 QUIT MENU_TOGGLE FAST_FORWARD SCREENSHOT FPS_TOGGLE SCREEN_FIT_TOGGLE (한 줄에 하나). SIGTERM = 세이브 쓰고 종료, SIGUSR1 = 종료, SIGUSR2 = 화면 저장.
// 환경변수: PEEL_SAVE PEEL_SYSTEM PEEL_OPTS PEEL_LOG PEEL_STATS PEEL_SHOTS PEEL_NODROP PEEL_NOAUDIO PEEL_AUDIO_MS
//           PEEL_LOGLEVEL(코어 로그: 0 DEBUG 1 INFO 2 WARN(기본) 3 ERROR) BANANA_TOP(위 패널 커넥터, 기본 DSI-2) BANANA_TOUCH
//           PEEL_SCREEN_FIT(위 화면: aspect = 비율 유지(기본), stretch = 늘리기, crop = 좌우 10% 잘라내기, half = 절충)
#define _GNU_SOURCE
#include "../include/peel_paths.h"
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <elf.h>
#include <poll.h>
#include <pthread.h>
#include <sys/eventfd.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sched.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <linux/input.h>
#include <linux/dma-buf.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm_fourcc.h>
#include <alsa/asoundlib.h>
#include <libretro.h>
#include "framegen.h"

// ---------------------------------------------------------------- 공통
static FILE *logf_;
#include "timing.h"
static struct display_meter meter;
static int trial_available, metrics_fd=-1;
static unsigned (*scale_status)(void);
static double t_start;
static volatile sig_atomic_t quit_req, shot_req, menu_req, menu_later, rec_req, dev_req;
static int manual_quit, restart_game;
// Private results consumed by play.sh. A manual load error (74) must
// never reboot a game just because it originally resumed automatically.
enum { EXIT_RESTART_GAME=87, EXIT_AUTO_FAILED=88 };
static int ff_on, fps_on;                       // 빨리 감기, FPS 표시
#include "session.h"
#include "log-checkpoint.h"
#include "panel-sampler.h"
#include "rec-core.h"
static void leave(int code) { log_drain(logf_,2000); _exit(code); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static double tcpu(void) { struct timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void say(const char *f, ...) {
    va_list a; va_start(a, f); fprintf(logf_, "[peel %8.3f] ", now() - t_start); vfprintf(logf_, f, a); fputc('\n', logf_); va_end(a);
}
#include "screen-idle.h"
static struct screen_idle idle = {.dir="/sys/class/backlight", .note="/run/peel-dark"};
static void die(const char *f, ...) {
    screen_idle_active(&idle,0);
    va_list a; va_start(a, f); fprintf(logf_, "[peel] FATAL: "); vfprintf(logf_, f, a); fputc('\n', logf_); va_end(a); leave(2);
}
static const char *envs(const char *k, const char *d) { const char *v = getenv(k); return v && *v ? v : d; }

// ---------------------------------------------------------------- GL / EGL / GBM (헤더 없이 dlsym)
union gbm_handle { void *ptr; int32_t s32; uint32_t u32; int64_t s64; uint64_t u64; };
static void *lgl, *(*egl_gpa)(const char *);
static void *gl_sym(const char *n) { void *p = dlsym(lgl, n); if (!p && egl_gpa) p = egl_gpa(n); return p; }
#define GLF(ret, n, args) static ret (*n) args
GLF(void, glGetIntegerv,(unsigned,int*)); GLF(void,glBindBuffer,(unsigned,unsigned));
GLF(void, glPixelStorei,(unsigned,int));
GLF(void, glTexImage2D,(unsigned,int,int,int,int,int,unsigned,unsigned,const void*));
GLF(void, glClearBufferfv,(unsigned,int,const float*));
GLF(void, glBlitFramebuffer,(int,int,int,int,int,int,int,int,unsigned,unsigned));
GLF(unsigned char, glIsEnabled,(unsigned));
GLF(void, glGenTextures, (int, unsigned *)); GLF(void, glBindTexture, (unsigned, unsigned)); GLF(void, glTexParameteri, (unsigned, unsigned, int));
GLF(void, glEGLImageTargetTexture2DOES, (unsigned, void *)); GLF(void, glGenFramebuffers, (int, unsigned *));
GLF(void, glBindFramebuffer, (unsigned, unsigned)); GLF(void, glFramebufferTexture2D, (unsigned, unsigned, unsigned, unsigned, int));
GLF(unsigned, glCheckFramebufferStatus, (unsigned)); GLF(void, glReadPixels, (int, int, int, int, unsigned, unsigned, void *));
GLF(void, glFlush, (void)); GLF(void, glFinish, (void)); GLF(void, glClearColor, (float, float, float, float)); GLF(void, glClear, (unsigned));
GLF(const char *, glGetString, (unsigned)); GLF(void, glDeleteFramebuffers, (int, const unsigned *)); GLF(void, glDeleteTextures, (int, const unsigned *));
GLF(void, glGenRenderbuffers, (int, unsigned *)); GLF(void, glBindRenderbuffer, (unsigned, unsigned));
GLF(void, glRenderbufferStorage, (unsigned, unsigned, int, int)); GLF(void, glFramebufferRenderbuffer, (unsigned, unsigned, unsigned, unsigned));
GLF(void, glDeleteRenderbuffers, (int, const unsigned *));
GLF(void, glViewport, (int, int, int, int)); GLF(void, glDisable, (unsigned)); GLF(void, glEnable, (unsigned)); GLF(void, glScissor, (int, int, int, int)); GLF(void, glColorMask, (unsigned char, unsigned char, unsigned char, unsigned char));
static void *(*gbm_bo_create)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
static void (*gbm_bo_destroy)(void *);
static union gbm_handle (*gbm_bo_get_handle)(void *);
static uint32_t (*gbm_bo_get_stride)(void *);
static uint64_t (*gbm_bo_get_modifier)(void *);
static void *(*eglCreateImageKHR)(void *, void *, unsigned, void *, const int *);
static unsigned (*eglDestroyImageKHR)(void *, void *);
static int (*eglGetError)(void);
static void *gbm, *egl_dpy, *egl_ctx;

// ---------------------------------------------------------------- 화면 (DRM/KMS)
struct screen {            // 0 = 위 패널, 1 = 아래 패널
    uint32_t conn, crtc, crtc_mask, plane, blob;
    drmModeModeInfo mode;
    uint32_t p_fb, p_crtc, p_sx, p_sy, p_sw, p_sh, p_cx, p_cy, p_cw, p_ch, p_rot, p_in_fence;   // 플레인 속성 id
    uint32_t c_mode, c_active, n_crtc;                                              // CRTC / 커넥터 속성 id
    uint64_t rot_reflect_y, rot_0;
    unsigned last_seq; int have_seq;
    char name[32];
};
struct buf { void *bo, *img; unsigned tex, fbo; uint32_t fb;
    int hud_rows,hud_width;
    // Diagnostic scanout map, opened only for PEEL_CONTENT_TRACE=2.
    int dma_fd;
    uint8_t *map;
    size_t length, stride;
};
static int drm_fd = -1, PW, PH;                 // 패널 크기
static struct screen scr[2];
#define NBUF 5
static int vk_spare = -1;        // Vulkan with a decoder thread: the slot the core copies into
// Keep the original RG DS top plane at native size, including while paused.
// Each output belongs to the same queue slot as its source, never the next frame.
static struct buf top_panel[NBUF];
// The lower image needs the same treatment only when an RG DS shows it on its upper panel.
static struct buf low_panel[NBUF];
static int fixed_top,fixed_low,screens_swapped,nearest_panel;
static struct buf bufs[NBUF];                   // 코어가 그리는 버퍼: 화면에 있는 것 / 플립 대기 / 완성돼 차례를 기다리는 것 / 그리는 중
static unsigned depth_rb;
static int vk_direct;                           // PEEL_VK_DIRECT=1: Vulkan core, no EGL/GL in this process
static struct framegen *top_fg;
static int want_top_fg;
static int FW, FH;                              // 코어 프레임 크기 (400x480 @1x)
static int cur;                                 // 지금 코어가 그리는 버퍼 (주 스레드만 씀)
// 아래는 주 스레드와 화면 스레드가 같이 쓴다 (mx 로 보호)
static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static pthread_t pres_thr; static int pres_on, pres_stop, wake_fd = -1;
static int pending;                             // 아직 안 온 플립 이벤트 수
static int b_front = -1, b_queued = -1, b_ready = -1;   // 화면에 있는 버퍼 / 플립 대기 / 완성돼 차례를 기다리는 것
static long ready_frame;
static double ready_t0;                         // b_ready 의 프레임이 입력을 읽은 때
static double ready_pub, queued_pub;            // when b_ready / b_queued was handed over
static int gpu_behind;                          // the image on the panels was still being drawn long after that (Vulkan)
static long shown, dropped;
static int modeset_done, need_rects = 1;
// Screen fit (top screen only; the bottom screen is 4:3 already). fit_mode = requested, fit_shown = on the planes now, fit_pick = last choice (cycling goes on from it even if the display refused it). Protected by mx
enum { FIT_ASPECT, FIT_STRETCH, FIT_CROP, FIT_HALF, FIT_16_10, FIT_N };
static const char *const fit_name[FIT_N] = {"aspect", "stretch", "crop", "half", "16:10"};
static int fit_mode, fit_shown, fit_pick;
static unsigned (*vert_status)(void);
static int vert_active = -1;
static int hud_capacity, hud_shown, hud_refused;
static double period = 1.0 / 60, flip_ts;       // 주사 주기, 마지막 플립 시각
static FILE *trf;                               // 시험용 (PEEL_TRACE): 프레임·플립마다 한 줄
static int trace_images;
static long top_flip_frame;                    // Last completed top flip, protected by mx.
static long shown_frame;                        // 화면에 올라가려고 대기 중인 그림의 프레임 번호
static long flips, missed_vbl, hitches;         // hitches: 새 그림 사이가 3 주사(50 ms) 이상 벌어진 횟수
static unsigned gap_max;                        // 구간 안에서 가장 길게 벌어진 간격 (주사 수)
static double lat_sum, bot_ts; static long lat_n;      // 입력을 읽은 때 -> 그 그림이 패널에 나간 때
static struct retro_hw_render_callback hw;
static int have_hw;

static uint32_t prop_id(uint32_t obj, uint32_t type, const char *name, uint64_t *reflect_y, uint64_t *rot0) {
    uint32_t id = 0;
    drmModeObjectProperties *pp = drmModeObjectGetProperties(drm_fd, obj, type);
    if (!pp) return 0;
    for (uint32_t i = 0; i < pp->count_props && !id; i++) {
        drmModePropertyRes *p = drmModeGetProperty(drm_fd, pp->props[i]);
        if (!p) continue;
        if (!strcmp(p->name, name)) {
            id = p->prop_id;
            if (reflect_y) for (int e = 0; e < p->count_enums; e++) {
                if (!strcmp(p->enums[e].name, "reflect-y")) *reflect_y = 1ull << p->enums[e].value;
                if (!strcmp(p->enums[e].name, "rotate-0")) *rot0 = 1ull << p->enums[e].value;
            }
        }
        drmModeFreeProperty(p);
    }
    drmModeFreeObjectProperties(pp);
    return id;
}
static uint64_t prop_val(uint32_t obj, uint32_t type, const char *name) {
    uint64_t v = 0;
    drmModeObjectProperties *pp = drmModeObjectGetProperties(drm_fd, obj, type);
    if (!pp) return 0;
    for (uint32_t i = 0; i < pp->count_props; i++) {
        drmModePropertyRes *p = drmModeGetProperty(drm_fd, pp->props[i]);
        if (p && !strcmp(p->name, name)) v = pp->prop_values[i];
        if (p) drmModeFreeProperty(p);
    }
    drmModeFreeObjectProperties(pp);
    return v;
}

#include PEEL_DRM_HEADER

// The planes' property ids. The plane and the panel are already chosen.
static void plane_lookup(struct screen *s) {
#define PP(f, nm) s->f = prop_id(s->plane, DRM_MODE_OBJECT_PLANE, nm, NULL, NULL)
    PP(p_fb, "FB_ID"); PP(p_crtc, "CRTC_ID"); PP(p_sx, "SRC_X"); PP(p_sy, "SRC_Y"); PP(p_sw, "SRC_W"); PP(p_sh, "SRC_H");
    PP(p_in_fence, "IN_FENCE_FD");
    PP(p_cx, "CRTC_X"); PP(p_cy, "CRTC_Y"); PP(p_cw, "CRTC_W"); PP(p_ch, "CRTC_H");
#undef PP
    s->p_rot = prop_id(s->plane, DRM_MODE_OBJECT_PLANE, "rotation", &s->rot_reflect_y, &s->rot_0);
}
static void drm_open(void) {
    drm_fd = platform_card();
    if (drm_fd < 0) die("open display card: %s", strerror(errno));
    // 메뉴(banana-ui)는 게임을 띄우기 전에 화면을 닫는다. 아직 쥐고 있으면 잠깐 기다릴 뿐, 빼앗지 않는다.
    int ok = 0;
    for (int t = 0; t < 300 && !ok; t++) { if (drmSetMaster(drm_fd) == 0) ok = 1; else usleep(10000); }
    if (!ok) die("DRM master 를 못 얻음 (다른 프로그램이 패널을 쥐고 있음): %s", strerror(errno));
    if (drmSetClientCap(drm_fd, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1) || drmSetClientCap(drm_fd, DRM_CLIENT_CAP_ATOMIC, 1)) die("atomic KMS 안 됨");
    drmModeRes *res = drmModeGetResources(drm_fd);
    if (!res) die("drmModeGetResources");
    const char *top = envs("BANANA_TOP", PEEL_TOP_CONNECTOR);
    int n = 0; uint32_t used_crtc = 0;
    for (int i = 0; i < res->count_connectors && n < 2; i++) {
        drmModeConnector *c = drmModeGetConnector(drm_fd, res->connectors[i]);
        if (!c) continue;
        if (c->connection == DRM_MODE_CONNECTED && c->count_modes > 0 && platform_panel(c)) {
            struct screen *s = &scr[n];
            memset(s, 0, sizeof *s);
            snprintf(s->name, sizeof s->name, "%s-%u", drmModeGetConnectorTypeName(c->connector_type), c->connector_type_id);
            s->conn = c->connector_id; s->mode = c->modes[0];
            for (int m = 0; m < c->count_modes; m++) if (c->modes[m].type & DRM_MODE_TYPE_PREFERRED) { s->mode = c->modes[m]; break; }
            for (int e = 0; e < c->count_encoders && !s->crtc; e++) {
                drmModeEncoder *en = drmModeGetEncoder(drm_fd, c->encoders[e]);
                if (!en) continue;
                for (int k = 0; k < res->count_crtcs; k++)
                    if ((en->possible_crtcs & (1u << k)) && !(used_crtc & (1u << k))) { s->crtc = res->crtcs[k]; used_crtc |= 1u << k; s->crtc_mask = 1u << k; break; }
                drmModeFreeEncoder(en);
            }
            if (s->crtc) n++;
        }
        drmModeFreeConnector(c);
    }
    if (n < 2) die("연결된 패널이 2개가 아님 (%d)", n);
    if (strcmp(scr[0].name, top)) { struct screen t = scr[0]; scr[0] = scr[1]; scr[1] = t; }   // 위 = 이름이 맞는 것, 없으면 두 번째
    drmModePlaneRes *pr = drmModeGetPlaneResources(drm_fd);
    for (int k = 0; k < 2; k++) {
        struct screen *s = &scr[k];
        platform_plane(pr, s, k);
        if (!s->plane) die("%s: 기본 플레인 없음", s->name);
        plane_lookup(s);
        s->c_mode = prop_id(s->crtc, DRM_MODE_OBJECT_CRTC, "MODE_ID", NULL, NULL);
        s->c_active = prop_id(s->crtc, DRM_MODE_OBJECT_CRTC, "ACTIVE", NULL, NULL);
        s->n_crtc = prop_id(s->conn, DRM_MODE_OBJECT_CONNECTOR, "CRTC_ID", NULL, NULL);
        if (drmModeCreatePropertyBlob(drm_fd, &s->mode, sizeof s->mode, &s->blob)) die("mode blob");
        say("%s 패널 %s: conn %u crtc %u plane %u, %ux%u, reflect-y %s", k ? "아래" : "위", s->name, s->conn, s->crtc, s->plane,
            s->mode.hdisplay, s->mode.vdisplay, s->rot_reflect_y ? "있음" : "없음");
    }
    if (pr) drmModeFreePlaneResources(pr);
    drmModeFreeResources(res);
    platform_dimensions();
    period = (double)scr[0].mode.htotal * scr[0].mode.vtotal / (scr[0].mode.clock * 1000.0);
    say("주사율 %.3f Hz", 1 / period);
}

static void egl_open(void) {
    void *lgbm = dlopen("libgbm.so.1", RTLD_NOW | RTLD_GLOBAL), *legl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL);
    lgl = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_GLOBAL);
    if (!lgbm || !legl || !lgl) die("dlopen gl: %s", dlerror());
    void *(*gbm_create_device)(int) = dlsym(lgbm, "gbm_create_device");
    gbm_bo_create = dlsym(lgbm, "gbm_bo_create"); gbm_bo_destroy = dlsym(lgbm, "gbm_bo_destroy");
    gbm_bo_get_handle = dlsym(lgbm, "gbm_bo_get_handle"); gbm_bo_get_stride = dlsym(lgbm, "gbm_bo_get_stride");
    gbm_bo_get_modifier = dlsym(lgbm, "gbm_bo_get_modifier");
    void *(*eglGetPlatformDisplay)(unsigned, void *, const long *) = dlsym(legl, "eglGetPlatformDisplay");
    unsigned (*eglInitialize)(void *, int *, int *) = dlsym(legl, "eglInitialize");
    unsigned (*eglBindAPI)(unsigned) = dlsym(legl, "eglBindAPI");
    void *(*eglCreateContext)(void *, void *, void *, const int *) = dlsym(legl, "eglCreateContext");
    unsigned (*eglMakeCurrent)(void *, void *, void *, void *) = dlsym(legl, "eglMakeCurrent");
    eglGetError = dlsym(legl, "eglGetError"); egl_gpa = dlsym(legl, "eglGetProcAddress");
    gbm = gbm_create_device(drm_fd);        // 화면 장치로 만든다 (RetroArch 와 같은 길: Mesa 가 Panfrost 를 뒤에 붙임)
    if (!gbm) die("gbm_create_device");
    egl_dpy = eglGetPlatformDisplay(0x31D7 /*EGL_PLATFORM_GBM_KHR*/, gbm, NULL);
    int a, b; if (!egl_dpy || !eglInitialize(egl_dpy, &a, &b)) die("eglInitialize 0x%x", eglGetError());
    eglBindAPI(0x30A0);
    const int ca[] = {0x3098, 3, 0x30FB, 1, 0x3038};
    egl_ctx = eglCreateContext(egl_dpy, NULL, NULL, ca);
    if (!egl_ctx || !eglMakeCurrent(egl_dpy, NULL, NULL, egl_ctx)) die("EGL context 0x%x", eglGetError());
    eglCreateImageKHR = egl_gpa("eglCreateImageKHR"); eglDestroyImageKHR = egl_gpa("eglDestroyImageKHR");
#define L(n) n = gl_sym(#n); if (!n) die("GL 함수 없음: " #n)
    L(glGetIntegerv); L(glBindBuffer); L(glPixelStorei); L(glTexImage2D); L(glClearBufferfv); L(glBlitFramebuffer); L(glIsEnabled);
    L(glGenTextures); L(glBindTexture); L(glTexParameteri); L(glEGLImageTargetTexture2DOES); L(glGenFramebuffers); L(glBindFramebuffer);
    L(glFramebufferTexture2D); L(glCheckFramebufferStatus); L(glReadPixels); L(glFlush); L(glFinish); L(glClearColor); L(glClear); L(glGetString);
    L(glDeleteFramebuffers); L(glDeleteTextures); L(glGenRenderbuffers); L(glBindRenderbuffer); L(glRenderbufferStorage); L(glFramebufferRenderbuffer);
    L(glDeleteRenderbuffers); L(glViewport); L(glDisable); L(glColorMask); L(glEnable); L(glScissor);
    say("GL: %s / %s", glGetString(0x1F02), glGetString(0x1F01));
}

#include "vk-direct.h"
static void read_frame(int b, unsigned char *px) {
    if (vk_direct) { vk_read(b, px); return; }
    glBindFramebuffer(0x8D40, bufs[b].fbo); glReadPixels(0, 0, FW, FH, 0x1908, 0x1401, px); glBindFramebuffer(0x8D40, 0);
}
static void buf_make(struct buf *b, int w, int h, int with_depth) {
    b->bo = gbm_bo_create(gbm, w, h, DRM_FORMAT_XRGB8888, 1 /*SCANOUT*/ | 4 /*RENDERING*/ | 16 /*LINEAR*/);
    if (!b->bo) die("gbm_bo_create %dx%d", w, h);
    uint32_t hd[4] = {gbm_bo_get_handle(b->bo).u32}, st[4] = {gbm_bo_get_stride(b->bo)}, of[4] = {0};
    if (trace_images == 2) {
        b->stride = st[0];
        b->length = b->stride * h;
        if (drmPrimeHandleToFD(drm_fd, hd[0], DRM_CLOEXEC, &b->dma_fd))
            die("scanout probe export: %s", strerror(errno));
        b->map = mmap(NULL, b->length, PROT_READ, MAP_SHARED, b->dma_fd, 0);
        if (b->map == MAP_FAILED) die("scanout probe map: %s", strerror(errno));
    }
    if (drmModeAddFB2(drm_fd, w, h, DRM_FORMAT_XRGB8888, hd, st, of, &b->fb, 0)) die("drmModeAddFB2: %s", strerror(errno));
    b->img = eglCreateImageKHR(egl_dpy, NULL, 0x30B0 /*EGL_NATIVE_PIXMAP_KHR*/, b->bo, NULL);
    if (!b->img) die("eglCreateImage 0x%x", eglGetError());
    glGenTextures(1, &b->tex); glBindTexture(0x0DE1, b->tex);
    int filter = 0x2601; // GL_LINEAR
#ifdef PEEL_SAMPLE_PANEL_TEXTURE
    // The compositor samples this texture directly when rotating into the two panel buffers.
    if (nearest_panel && with_depth) filter = 0x2600; // GL_NEAREST
#endif
    glTexParameteri(0x0DE1, 0x2801, filter); glTexParameteri(0x0DE1, 0x2800, filter);
    glEGLImageTargetTexture2DOES(0x0DE1, b->img);
    glGenFramebuffers(1, &b->fbo); glBindFramebuffer(0x8D40, b->fbo);
    glFramebufferTexture2D(0x8D40, 0x8CE0, 0x0DE1, b->tex, 0);
    if (with_depth && depth_rb) glFramebufferRenderbuffer(0x8D40, 0x821A, 0x8D41, depth_rb);
    unsigned st2 = glCheckFramebufferStatus(0x8D40);
    if (st2 != 0x8CD5) die("FBO 불완전 0x%x", st2);
    glViewport(0, 0, w, h); glDisable(0x0C11); glColorMask(1, 1, 1, 1); glClearColor(0, 0, 0, 1); glClear(0x4000);
    glBindFramebuffer(0x8D40, 0); glBindTexture(0x0DE1, 0);
}
static void buf_free(struct buf *b) {
    // A Vulkan source may also have a GLES sampling view.
    // GBM panel targets are ordinary GL buffers on either path.
    if (vk_direct && !b->bo) {
        if (b->tex) glDeleteTextures(1, &b->tex);
        if (b->img) eglDestroyImageKHR(egl_dpy, b->img);
        if (b->map) vk_buf_free(b - bufs);
        return;
    }
    if (!b->bo) return;
    if (b->map) { munmap(b->map, b->length); close(b->dma_fd); }
    glDeleteFramebuffers(1, &b->fbo); glDeleteTextures(1, &b->tex);
    if (b->img) eglDestroyImageKHR(egl_dpy, b->img);
    drmModeRmFB(drm_fd, b->fb); gbm_bo_destroy(b->bo); memset(b, 0, sizeof *b);
}
// The upper margin is outside the original KMS source rectangle. Reserve
// rows above the GL image, without moving either core viewport or copying
// the game. Rounding to even rows keeps the reflected plane aligned.
static int margin_rows(int game_h,int margin,int panel_h) {
    return margin>0 && panel_h>0 ? 2*((margin*game_h+panel_h)/(2*panel_h)) : 0;
}
static int margin_capacity(int w) {
    int game_h=w*240/400, panel_h=(PW*game_h/w)&~1;
    return margin_rows(game_h,(PH-panel_h)/2,panel_h);
}
#include "top-layout.h"
#include PEEL_PANELS_HEADER
static void bufs_make(int w, int h) {
    FW = w; FH = h;
    if (vk_direct) {
        for (int i = 0; i < NBUF; i++) vk_buf_make(i, w, h);
        layout_init();
        panels_setup();
        cur = 0; need_rects = 1;
        vk_spare = !strcmp(envs("PEEL_VK_DECODER", "0"), "1") ? NBUF - 1 : -1;
        say("Vulkan output %dx%d x%d, KMS fence %s", w, h, NBUF, scr[0].p_in_fence && scr[1].p_in_fence ? "yes" : "no");
        return;
    }
    hud_capacity=platform_hud_capacity(w);
    hud_shown=hud_refused=0;
    h+=hud_capacity;
    if (have_hw && (hw.depth || hw.stencil)) {
        glGenRenderbuffers(1, &depth_rb); glBindRenderbuffer(0x8D41, depth_rb); glRenderbufferStorage(0x8D41, 0x88F0, w, h);
    }
    for (int i = 0; i < NBUF; i++) buf_make(&bufs[i], w, h, 1);
    layout_init();
    panels_setup();
    glViewport(0,0,FW,FH);
    glFinish();
    if (want_top_fg) {
        top_fg = framegen_create(w, h, (int)(240 * (w / 400.0)));
        say("top frame generation %s (%dx%d)", top_fg ? "ready" : "unavailable", w, h);
    }
    cur = 0; need_rects = 1;
    say("버퍼 %dx%d x%d (%.1f MB)", w, h, NBUF, w * h * 4 * NBUF / 1048576.0);
}
static uintptr_t get_fb(void) { return bufs[cur].fbo; }
static retro_proc_address_t get_proc(const char *n) { return vk_direct ? NULL : (retro_proc_address_t)gl_sym(n); }

// 코어 프레임 안에서 위/아래 화면이 있는 곳 (기본 배치: 위 400x240, 그 아래 가운데 320x240). 화면 좌표(위가 0).
static void screen_rect(int s, int *x, int *y, int *w, int *h) {
    double k = FW / 400.0;
    if (s == 0) { *x = 0; *y = 0; *w = FW; *h = (int)(240 * k); }
    else { *x = (int)(40 * k); *y = (int)(240 * k); *w = (int)(320 * k); *h = FH - (int)(240 * k); }
}
// Frame pixels cut from EACH side of the top screen: crop 10% (400x240 -> central 320x240), half-way 3%. Always even.
static int top_cut(int fit) { return (fit == FIT_CROP ? FW / 10 : fit == FIT_HALF ? FW * 3 / 100 : 0) & ~1; }
// 패널 안에서 그 화면이 놓일 곳 (기본: 비율 유지, 가운데). 위 화면만: stretch/crop = 패널 가득, half = 1024x690 가운데
static void panel_rect(int s, int *x, int *y, int *w, int *h) {
    if (s == 0 && fit_mode != FIT_ASPECT) {
        *x = 0; *w = PW; *h = fit_mode == FIT_16_10 ? (PW * 10 / 16) & ~1 : fit_mode == FIT_HALF ? (PW * 690 / 1024) & ~1 : PH;
        if (*h > PH) *h = PH;
        *y = edge_y(*h);
        return;
    }
    int sx, sy, sw, sh; screen_rect(s, &sx, &sy, &sw, &sh);
    *w = PW; *h = PW * sh / sw;
    if (*h > PH) { *h = PH; *w = PH * sw / sh; }
    *w &= ~1; *h &= ~1;
    *x = (PW - *w) / 2; *y = s ? (PH - *h) / 2 : edge_y(*h);
}
// The new rectangles go out with the next presented frame (plane update only, no modeset).
static void screen_fit_set(int fit) {
    if (fit < 0 || fit >= FIT_N || vert_status) return;
    pthread_mutex_lock(&mx);
    if (fit!=fit_pick) meter.invalid=1;
    fit_pick = fit;
    if (fit_mode != fit) { fit_mode = fit; if (!fixed_top) need_rects = 1; say("screen fit: %s", fit_name[fit]); }
    pthread_mutex_unlock(&mx);
}
static int fit_notice_pending;
static void screen_fit_next(void) {
    if (!vert_status) screen_fit_set((fit_pick + 1) % FIT_N);
    fit_notice_pending=1;
}

static void trace_scanout(const struct buf *b, long frame) {
    int x, y, width, height;
    screen_rect(0, &x, &y, &width, &height);
    if (fixed_top) { x=0; y=0; width=PW; height=PH; }
    double start = now();
    struct dma_buf_sync sync = {.flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ};
    if (ioctl(b->dma_fd, DMA_BUF_IOCTL_SYNC, &sync)) die("scanout probe read: %s", strerror(errno));
    uint64_t hash = UINT64_C(14695981039346656037);
    // Reading every word of uncached scanout memory can cost a VBlank.
    // Use a fixed 4x4 sampling grid. Mode 1 is the full-image reference.
    // Sample the same source rows as the top KMS plane. Vulkan scanout is
    // top-down; using the GL reflection here sampled the lower screen.
    const int first = fixed_top ? 0 : (vk_direct ? y : FH - y - height);
    for (int row = first; row < first + height; row += 4) {
        const uint32_t *pixels = (const uint32_t *)(b->map + row * b->stride) + x;
        for (int i = 0; i < width; i += 4) {
            hash ^= pixels[i] & 0xffffff;
            hash *= UINT64_C(1099511628211);
        }
    }
    sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ;
    if (ioctl(b->dma_fd, DMA_BUF_IOCTL_SYNC, &sync)) die("scanout probe end: %s", strerror(errno));
    fprintf(trf, "H %ld %016llx %.3f\n", frame, (unsigned long long)hash, (now()-start)*1000);
}
static double commit_cost, queued_t0;
static void on_flip(int fd, unsigned seq, unsigned sec, unsigned usec, unsigned crtc, void *u) {
    (void)fd; (void)u;
    if (pending > 0 && --pending == 0) {            // 두 패널 모두 넘어감: 대기하던 버퍼가 화면에, 그 전 버퍼는 다시 쓸 수 있음
        if (b_queued >= 0) {
            b_front = b_queued; b_queued = -1;
            if (vk_direct) gpu_behind = fence_time(vk_fence[b_front]) - queued_pub > 1.5 * period;
        }
        pthread_cond_broadcast(&cv);
    }
    for (int s = 0; s < 2; s++) if (scr[s].crtc == crtc) {
        if (scr[s].have_seq && seq - scr[s].last_seq > 1 && s == 0) { unsigned g = seq - scr[s].last_seq; missed_vbl += g - 1; if (g >= 3) hitches++; if (g > gap_max) gap_max = g; }
        scr[s].last_seq = seq; scr[s].have_seq = 1;
        if (s==0) meter_flip(&meter,(uint64_t)sec*1000000+usec,shown_frame,
                            meter.frame?0:(uint64_t)((now()-t_start)*1000000));
        if (s == 1) {
            meter_bottom(&meter,(uint64_t)sec*1000000+usec,shown_frame);
            bot_ts = sec + usec * 1e-6;
        }
        if (s == 0 && trace_images == 2) {
            int displayed = b_queued >= 0 ? b_queued : b_front;
            if (displayed >= 0) trace_scanout(fixed_top ? &top_panel[displayed] : &bufs[displayed], shown_frame);
        }
        if (s == 0 && trf) fprintf(trf, "F %u %.4f %ld\n", seq, sec + usec * 1e-6 - t_start, shown_frame);
        if (s == 0) { top_flip_frame = shown_frame; flip_ts = sec + usec * 1e-6; flips++; if (queued_t0) { lat_sum += flip_ts - queued_t0; lat_n++; queued_t0 = 0; } }
    }
}
// The plane rectangles that show the game frame on panel s (screen fit applied). Also used to come back from the menu.
// The counter uses at most the bar of a centered image, even when a low image leaves twice that.
#include PEEL_PRESENT_HEADER
#ifdef PEEL_PRESENTER_CADENCE
static int pub_repeat,ready_repeat;
// The previous flip may still be pending when the producer publishes.
// After both panels complete, leave the first refresh for the repeat.
// A fresh wakeup can replace this image or stop the presenter.
static int repeat_hold_ms(double refresh, double age, double input_age) {
    if (age<0 || input_age>refresh*2.0) return 0;
    double left=refresh*1.01-age;
    return left>0 ? (int)(left*1000)+1 : 0;
}
#endif
static void *presenter(void *arg) {
    (void)arg;
    prctl(PR_SET_NAME, "peel:present");
    struct pollfd pf[2] = {{drm_fd, POLLIN, 0}, {wake_fd, POLLIN, 0}};
    pthread_mutex_lock(&mx);
    int hold=0;
    while (!pres_stop) {
        int retry = pending == 0 && b_ready >= 0;       // 올릴 것이 남아 있으면(commit 이 EBUSY 였음) 곧 다시 해 본다
        pthread_mutex_unlock(&mx);
        poll(pf, 2, hold ? hold : retry ? 2 : 500);
        hold=0;
        pthread_mutex_lock(&mx);
        if (pf[1].revents & POLLIN) { uint64_t v; if (read(wake_fd, &v, sizeof v) < 0) {} }
        if (pf[0].revents & POLLIN) { drmEventContext ev = {.version = 3, .page_flip_handler2 = on_flip}; drmHandleEvent(drm_fd, &ev); }
        if (pending == 0 && b_ready >= 0 && !pres_stop) {
#ifdef PEEL_PRESENTER_CADENCE
            if (ready_repeat && top_flip_frame>0 && top_flip_frame==ready_frame-2) {
                const double stamp=now();
                hold=repeat_hold_ms(period,stamp-flip_ts,stamp-ready_t0);
                if (hold) continue;
            }
#endif
            int e = present(b_ready);
            if (e == 0) { queued_t0 = ready_t0; queued_pub = ready_pub; shown_frame = ready_frame; b_ready = -1; shown++; pthread_cond_broadcast(&cv); }
            else if (e != -EBUSY) { say("commit 실패: %s", strerror(-e)); b_ready = -1; pthread_cond_broadcast(&cv); }
        }
    }
    pthread_mutex_unlock(&mx);
    return NULL;
}
static void presenter_start(void) {
    if (wake_fd < 0) wake_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    pres_stop = 0;
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 256 * 1024);   // 기본 8 MB 스택은 필요 없다
    if (pthread_create(&pres_thr, &at, presenter, NULL)) die("pthread_create");
    pthread_attr_destroy(&at);
    struct sched_param sp = {.sched_priority = 2};
    pthread_setschedparam(pres_thr, SCHED_FIFO, &sp);     // 하는 일이 아주 짧다: 주사 직후 바로 깨어나게 (안 되면 그냥 둔다)
    pres_on = 1;
}
// 화면 스레드를 멈춘다. 남은 플립 이벤트는 여기서 받아 낸다
static void presenter_stop(void) {
    if (!pres_on) return;
    pthread_mutex_lock(&mx); pres_stop = 1; pthread_mutex_unlock(&mx);
    uint64_t one = 1; if (write(wake_fd, &one, sizeof one) < 0) {}
    pthread_join(pres_thr, NULL); pres_on = 0;
    double t = now(); struct pollfd pf = {drm_fd, POLLIN, 0};
    while (pending > 0 && now() - t < 0.3) if (poll(&pf, 1, 50) > 0) { drmEventContext ev = {.version = 3, .page_flip_handler2 = on_flip}; drmHandleEvent(drm_fd, &ev); }
    pending = 0; b_ready = b_queued = -1;
}
// 내놓은 그림을 화면 스레드가 가져갈 때까지(= 앞 플립이 끝날 때까지) 기다린다.
// limit = seconds the caller may still wait. The game loop passes the time left before
// the allowed presentation lag runs out, so a late flip cannot block indefinitely.
static void wait_taken_locked(double limit) {
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    long ns = limit > 0.25 ? 250000000L : limit < 0 ? 0 : (long)(limit * 1e9);
    ts.tv_nsec += ns; while (ts.tv_nsec >= 1000000000) { ts.tv_sec++; ts.tv_nsec -= 1000000000; }
    while (b_ready >= 0) if (pthread_cond_timedwait(&cv, &mx, &ts)) break;
}

static void wait_taken(double limit) {
    pthread_mutex_lock(&mx);
    wait_taken_locked(limit);
    pthread_mutex_unlock(&mx);
}

// Keep an already rendered frame only within the current frame's spare
// time. The normal post-publish wait uses the remaining budget.
static double ready_budget(double period, double remaining) {
    if (remaining <= 0) return 0;
    return remaining < 0.45 * period ? remaining : 0.45 * period;
}
static long ready_attempts, ready_taken;

// 주 스레드: 방금 그린 버퍼(cur)를 내놓고, 다음에 그릴 빈 버퍼를 고른다
static long pub_frame;
static void publish(double t0, double deadline) {
    pthread_mutex_lock(&mx);
    // A GPU that is several images behind finishes them one by one. Replacing the waiting image then leaves the
    // newest one, which is always the last to be finished: most images are never shown and the next flip waits
    // for the whole backlog. Hand over at the pace of the GPU instead, which also keeps the backlog short.
    if (b_ready >= 0 && gpu_behind && !ff_active) wait_taken_locked(4 * period);
#ifdef PEEL_ASYNC_COMPOSITOR
    // Asynchronous composition can finish a second submission before KMS
    // accepts the first one. Let the presenter take it before replacement.
    // Bound the wait in case a panel stops sending completion events.
    if (b_ready>=0 && vk_direct && PEEL_ASYNC_COMPOSITOR && !ff_active) {
        ++ready_attempts;
        wait_taken_locked(2*period);
        if (b_ready<0) ++ready_taken;
    }
#endif
    if (b_ready >= 0 && deadline > 0) {
        double spare = ready_budget(period, deadline - now());
        if (spare > 0) {
            ++ready_attempts;
            wait_taken_locked(spare);
            if (b_ready < 0) ++ready_taken;
        }
    }
    if (b_ready >= 0) dropped++;                        // 차례를 기다리던 그림이 아직 못 나갔다: 더 새 그림으로 바꾼다
#ifdef PEEL_PRESENTER_CADENCE
    ready_repeat=pub_repeat;
#endif
    b_ready = cur; ready_t0 = t0; ready_frame = pub_frame; ready_pub = now();
    for (int i = 0; i < NBUF; i++) if (i != b_front && i != b_queued && i != b_ready && i != vk_spare) { cur = i; break; }
    pthread_mutex_unlock(&mx);
    uint64_t one = 1; if (write(wake_fd, &one, sizeof one) < 0) {}
}
// With a flip already queued, a pair of short frames leaves room to poll
// the next input closer to scanout. Never wait for a second refresh.
static double poll_phase(double period, double lag, double last, double run) {
    if (lag >= 0.45 * period || last >= 0.55 * period || run >= 0.55 * period) return 0;
    // Predict the next run conservatively. Keep the existing phase for
    // marginal pairs and reserve at least 28% of a refresh for fast pairs.
    double target = 0.92 * period - (last > run ? last : run);
    return target < 0.42 * period ? 0.42 * period :
           target > 0.72 * period ? 0.72 * period : target;
}

// After a core repeat, publishing the next Vulkan image just before the
// next vblank can shorten a two-refresh hold to one. Only use spare time
// when the last top flip is known, never delay late frames or catch-up.
static double repeat_slack(double refresh, double age, double spare) {
    const double wait = refresh * PEEL_REPEAT_PHASE - age;
    return wait > 0 && wait < refresh * 0.75 && wait + refresh * 0.25 < spare ? wait : 0;
}

static void align_next_poll(double lag, double last, double run) {
    const double phase = poll_phase(period, lag, last, run);
    if (!phase) return;
    pthread_mutex_lock(&mx);
    const double flip = flip_ts;
    const int queued = pending && b_ready < 0;
    pthread_mutex_unlock(&mx);
    if (queued) {
        const double age = now() - flip;
        if (age >= 0 && age < phase) {
            struct timespec ts = {0, (long)((phase - age) * 1e9)};
            nanosleep(&ts, NULL);
        }
    }
}

// ---------------------------------------------------------------- 소리 (ALSA)
// 코어는 에뮬레이션이 간 만큼만 소리를 낸다. 게임이 60 을 못 내면 그만큼 소리가 모자란다.
//  - 버퍼(기본 170 ms)에 a_target(80 ms)쯤 차 있게 재생 속도를 ±1% 조절한다 (시계 차이와 작은 흔들림).
//  - 그래도 a_low(52 ms) 아래로 내려가면, 방금 낸 소리 끝에서 가장 비슷하게 이어지는 8~25 ms 를 찾아 한 번 더 붙인다
//    (음높이는 그대로, 길이만 늘어남). 버퍼가 비어 뚝 끊기고 다시 채우는 것보다 훨씬 덜 거슬린다.
//  - 긴 멈춤(셰이더·장면 전환)으로 정말 비면 짧은 무음(a_low) 뒤에 서서히 키워 다시 시작한다.
static snd_pcm_t *pcm;
static double a_in_rate = 32728, a_pos;          // a_pos: 다음 출력 샘플의 입력 위치 (-1..0 = 앞 묶음의 마지막 샘플과 사이)
static int16_t a_prev[2];
static snd_pcm_uframes_t a_buf;
static long a_target, a_low, a_fill, a_peak;
static double a_observed, a_depth_sum;
static long a_under, a_drop, a_frames, a_stretch;
static int a_fade, a_since, a_grain;
static int (*video_playing)(void);
static int video_active;
static long video_start_samples;

// At movie entry the first decoded frames can take several audio periods.
// Build a small reserve from recent audio, then taper back to the user's
// normal watermark. Measure the window in source samples, not wall time.
static long audio_entry_low(void) {
    if (!video_start_samples || ff_active) return a_low;
    long limit = (long)a_buf / 2;
    if (limit > 96 * 48) limit = 96 * 48;
    if (limit <= a_low) return a_low;
    double fade = video_start_samples / a_in_rate;
    return a_low + (long)((limit - a_low) * (fade < 1.0 ? fade : 1.0));
}
static double a_drift;
// Smooth the rate correction across ALSA period boundaries. Weight by
// elapsed audio, including cores which deliver one sample per callback.
// A genuine shortage still gets the full correction immediately.
static double audio_drift(double previous, long fill, long target, long low, double frames) {
    if (target <= 0) return 0;
    double e = (double)(fill - target) / target;
    e = e < -1 ? -1 : e > 1 ? 1 : e;
    if (fill <= low) return e;
    if (frames <= 0) return previous;
    // Drain a backlog continuously. A one-sample change at the high
    // watermark used to switch from a filtered rate to an instant 1.5x
    // correction. Keep the normal filter within half the safety band.
    const double band = target - low;
    const double surplus = fill - target;
    const double alpha = frames / (2400.0 + frames);
    if (band <= 0 || surplus <= band * .5) return previous + (e - previous) * alpha;
    if (surplus >= band) return e < 2. / 3. ? 1.5 * e : 1.;
    const double ramp = 2. * surplus / band - 1.;
    return previous + (e * (1. + .5 * ramp) - previous) * (alpha + (1. - alpha) * ramp);
}
#define AH 2048
static int16_t a_hist[2 * AH]; static int a_hn; // 방금 내보낸 소리 (늘여 붙일 재료)
static void audio_prime(int err, long fill) {
    static const int16_t z[2 * 1024];
    if (err) { a_under++; snd_pcm_recover(pcm, err, 1); }
    a_drift=0; a_pos=0; a_prev[0]=a_prev[1]=0;
    long want = fill;
    while (want > 0) { snd_pcm_sframes_t n = snd_pcm_writei(pcm, z, want > 1024 ? 1024 : want); if (n <= 0) break; want -= n; }
    a_fill=fill-want; a_hn = 0; a_fade = 128; a_since = 0; a_grain = 0;
}
// Count audio samples, not menu time or frames rendered. After repeated
// underruns recover the normal buffer, then ease back to the requested one.
static int a_short, a_strikes;
static long a_quiet, a_last_error, a_play_frames;
static void audio_window(int ms) {
    a_target=ms*48;
    a_low=(ms==80?52:ms==64?42:32)*48;
#ifdef PEEL_AUDIO_PREROLL
    // Leave a full extra ALSA period for a delayed callback. Do not
    // change the short-latency mode, even during its recovery window.
    if (ms==80 && !a_short && a_buf>=2*80*48) a_low=64*48;
#endif
    if (a_target > (long)a_buf / 2) { a_target = a_buf / 2; a_low = a_target * 5 / 8; }
}
static void audio_restart(int err) {
    if (err && a_short && !ff_active) {
        if (a_play_frames-a_last_error > 2*a_in_rate) a_strikes=0;
        a_last_error=a_play_frames;
        if (++a_strikes >= 3 || a_quiet) {
            audio_window(80);
            a_quiet=a_play_frames+(long)(10*a_in_rate);
            a_strikes=0;
        }
    }
    audio_prime(err,audio_entry_low());
}
static void audio_advance(size_t frames) {
    // Fast-forward skips queued sound. It cannot demonstrate stable playback.
    if (!a_short || ff_active) return;
    a_play_frames += frames;
    if (a_quiet && a_play_frames>=a_quiet) {
        int mid=a_target>64*48;
        audio_window(mid?64:48);
        a_quiet=mid?a_play_frames+(long)(3*a_in_rate):0;
        a_drift=0;
    }
}
// One retry per video frame for a short real-audio burst. The deadline
// excludes the last millisecond of the remaining pacing budget.
static double audio_deadline;
static long audio_retries, audio_recovered;
static int retry_ms(double remaining, int real, int count, long result) {
    if (!real || result != -EAGAIN || count <= 0 || count > 240 || remaining < 0.002) return 0;
    return remaining >= 0.006 ? 5 : (int)((remaining - 0.001) * 1000);
}
static void a_write(const int16_t *s, int n, int real) {
    snd_pcm_sframes_t w = snd_pcm_writei(pcm, s, n);
    if (w == -EAGAIN && audio_deadline > 0) {
        const int budget = retry_ms(audio_deadline - now(), real, n, w);
        if (budget) {
            audio_deadline = 0;
            ++audio_retries;
            // A timeout may still leave room for a batch smaller than
            // ALSA's poll threshold. Keep the actual write nonblocking.
            snd_pcm_wait(pcm, budget);
            w = snd_pcm_writei(pcm, s, n);
            if (w > 0) audio_recovered += w;
        }
    }
    if (w == -EPIPE || w == -ESTRPIPE) {
        // Nothing in this batch reached the device. Count it even when
        // recovery succeeds, and never retry audio from before the reset.
        if (real) a_drop += n;
        audio_restart((int)w);
        return;
    }
    if (w < 0) w = 0;
    if (w < n) a_drop += n - w;
    a_fill += w; if (real) a_since += w;
    n = (int)w; if (!n) return;
    rec_audio(s, n);
    if (n >= AH) { memcpy(a_hist, s + 2 * (n - AH), sizeof a_hist); a_hn = AH; return; }
    if (a_hn + n > AH) { int d = a_hn + n - AH; memmove(a_hist, a_hist + 2 * d, 4 * (a_hn - d)); a_hn -= d; }
    memcpy(a_hist + 2 * a_hn, s, 4 * n); a_hn += n;
}
static void audio_stretch(void) {
    enum { W = 192, KMIN = 384, KMAX = 1200 };
    static int16_t g[2 * KMAX];
    if (a_hn < KMAX + W) return;
    const int16_t *e = a_hist + 2 * a_hn, *a = e - 2 * W;
    long best = 0x7fffffff; int bk = 0;
    for (int k = KMIN; k <= KMAX; k += 2) {
        const int16_t *b = a - 2 * k; long sad = 0;
        for (int i=0; i<2*W && sad<best; i+=4) {
            // Compare L/R independently so out-of-phase content cannot cancel.
            sad+=abs(a[i]-b[i])+abs(a[i+1]-b[i+1]);
        }
        // Prefer a continuous boundary when several periods are similar.
        sad+=16L*(abs(e[-2]-b[2*W])+abs(e[-1]-b[2*W+1]));
        if (sad < best) { best = sad; bk = k; }
    }
    memcpy(g, e - 2 * bk, 4 * bk);
    // Ramp the offset out over 1 ms. The last sample still joins the
    // incoming stream at its original phase.
    for (int ch=0;ch<2;++ch) {
        int delta=e[ch-2]-g[ch];
        for (int i=0;i<48;i++) {
            int v=g[2*i+ch]+delta*(48-i)/48;
            g[2*i+ch]=(int16_t)(v>32767?32767:v<-32768?-32768:v);
        }
    }
    long before=a_fill;
    a_write(g,bk,0);
    if (a_fill>before) { a_stretch+=a_fill-before; a_since=0; a_grain=bk; }
}
static long audio_start_threshold(int low_latency, unsigned long buffer) {
#ifdef PEEL_AUDIO_PREROLL
    // The initial silence alone must not start playback during core
    // startup. Start as real samples bring the queue to its target.
    if (!low_latency && buffer>=2*80*48) return 80*48;
#else
    (void)low_latency;
    (void)buffer;
#endif
    return 1;
}
static void audio_open(double rate) {
    a_in_rate = rate;
    if (getenv("PEEL_NOAUDIO")) return;
    if (snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0) { say("소리 장치를 못 엶"); pcm = NULL; return; }
    snd_pcm_uframes_t bs = atoi(envs("PEEL_AUDIO_MS", "170")) * 48, per = 480;
    snd_pcm_hw_params_t *hp; snd_pcm_hw_params_alloca(&hp);
    unsigned r = 48000; int ok = 0;
    if (snd_pcm_hw_params_any(pcm, hp) >= 0 && snd_pcm_hw_params_set_access(pcm, hp, SND_PCM_ACCESS_RW_INTERLEAVED) >= 0 &&
        snd_pcm_hw_params_set_format(pcm, hp, SND_PCM_FORMAT_S16_LE) >= 0 && snd_pcm_hw_params_set_channels(pcm, hp, 2) >= 0 &&
        snd_pcm_hw_params_set_rate_near(pcm, hp, &r, 0) >= 0 && r == 48000 && snd_pcm_hw_params_set_buffer_size_near(pcm, hp, &bs) >= 0) {
        snd_pcm_hw_params_set_period_size_near(pcm, hp, &per, 0);
        ok = snd_pcm_hw_params(pcm, hp) >= 0;
    }
    if (!ok && snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, 48000, 1, 170000) < 0) {
        say("소리 설정 실패"); snd_pcm_close(pcm); pcm = NULL; return;
    }
    snd_pcm_get_params(pcm, &a_buf, &per);
    snd_pcm_sw_params_t *sp; snd_pcm_sw_params_alloca(&sp);
    a_short=!strcmp(envs("PEEL_LOW_LATENCY","0"),"1");
    if (snd_pcm_sw_params_current(pcm, sp) >= 0) {
        snd_pcm_sw_params_set_start_threshold(pcm, sp, audio_start_threshold(a_short,a_buf));
        snd_pcm_sw_params(pcm, sp);
    }
    a_play_frames=a_quiet=a_last_error=a_strikes=0;
    audio_window(a_short?48:80);
    say("소리: 코어 %.0f Hz -> 48000 Hz, 버퍼 %lu 프레임 (%.0f ms), 주기 %lu, 목표 %ld ms", rate, (unsigned long)a_buf, a_buf / 48.0, (unsigned long)per, a_target / 48);
    audio_restart(0);
}
// 메뉴를 열 때 소리를 멈추고, 닫을 때 다시 시작한다
#ifdef PEEL_AUDIO_PREROLL
// The menu's short sounds never fill the queue as far as the game does.
static void audio_threshold(long frames) {
    snd_pcm_sw_params_t *sp; snd_pcm_sw_params_alloca(&sp);
    if (snd_pcm_sw_params_current(pcm, sp) < 0) return;
    snd_pcm_sw_params_set_start_threshold(pcm, sp, frames);
    snd_pcm_sw_params(pcm, sp);
}
#else
#define audio_threshold(frames) ((void)0)
#endif
static void audio_resume(long fill) {
    rec_pause(0);
    if (!pcm) return;
    audio_threshold(audio_start_threshold(a_short,a_buf));
    snd_pcm_prepare(pcm);
    audio_prime(0,fill);
}
static void audio_pause(int on) {
    if (!on) { audio_resume(a_low); return; }
    rec_pause(1);
    if (pcm) { snd_pcm_drop(pcm); audio_threshold(1); }
}
static size_t audio_batch(const int16_t *d, size_t n) {
    a_frames += n;
    if (!pcm || !n) return n;
    static int16_t out[2 * 2048];
    snd_pcm_sframes_t av = snd_pcm_avail(pcm);
    if (av < 0) { audio_restart((int)av); av = snd_pcm_avail(pcm); if (av < 0) return n; }
    audio_advance(n);
    a_fill = (long)a_buf - av;
    if (ff_active && a_fill > a_target) { a_drift=0; a_pos=0; a_hn=0; a_since=0; return n; }                    // 빨리 감기: 버퍼가 받을 만큼만 낸다
    // Track elapsed samples on both renderers. Do not carry a fast-forward
    // correction or old menu audio into the normal playback clock.
    double produced = n * 48000.0 / a_in_rate;
    a_drift = ff_active ? 0 : audio_drift(a_drift, a_fill, a_target, a_low, produced);
    const double e = a_drift;
    if (!ff_active) {
        a_observed += produced;
        a_depth_sum += produced * a_fill;
        if (a_fill > a_peak) a_peak = a_fill;
    }
    double step = a_in_rate / 48000.0 * (1.0 + 0.01 * e);        // 버퍼가 차면 조금 빨리, 비면 조금 천천히
    size_t o = 0;
    double p = a_pos;
    for (;;) {
        long i = (long)(p < 0 ? -1 : p);
        if (i + 1 >= (long)n) break;
        double f = p - i;
        const int16_t *x = i < 0 ? a_prev : d + 2 * i, *y = d + 2 * (i + 1);
        int l = (int)(x[0] + (y[0] - x[0]) * f), r = (int)(x[1] + (y[1] - x[1]) * f);
        if (a_fade) { l = l * (128 - a_fade) / 128; r = r * (128 - a_fade) / 128; a_fade--; }
        out[2 * o] = (int16_t)l; out[2 * o + 1] = (int16_t)r;
        p += step;
        if (++o == 2048) { a_write(out, o, 1); o = 0; }
    }
    a_pos = p - n; a_prev[0] = d[2 * n - 2]; a_prev[1] = d[2 * n - 1];
    if (o) a_write(out, o, 1);
    const long low = audio_entry_low();
    if (low > a_low && a_fill < low && a_since > 0) {
        // A decoded pair of frames may cost five times its audio duration.
        // Only expand newly accepted sound, with bounded work per callback.
        // Stop early on a short write, an empty history or a device reset.
        if (a_since >= (a_grain + 4) / 5) {
            const long budget = a_since * 5L;
            const long start = a_fill;
            for (int i = 0; i < 5 && a_fill < low && a_fill - start < budget; ++i) {
                const long before = a_fill;
                audio_stretch();
                if (!a_hn || a_fill - before < a_grain) break;
            }
        }
    } else if (a_fill < a_low && a_since >= a_grain && !ff_active) {
        audio_stretch();
    }
    if (video_start_samples)
        video_start_samples = n >= (size_t)video_start_samples ? 0 : video_start_samples - (long)n;
    if (a_observed >= 48000. * 10) {
        say("Audio queue: mean=%.1f ms peak=%.1f ms target=%ld ms underruns=%ld lost=%ld ms",
            a_depth_sum / a_observed / 48., a_peak / 48., a_target / 48, a_under, a_drop / 48);
        a_observed = a_depth_sum = 0;
        a_peak = 0;
    }
    return n;
}
static void audio_one(int16_t l, int16_t r) { int16_t s[2] = {l, r}; audio_batch(s, 1); }

// ---------------------------------------------------------------- 입력 (evdev)
static int pad_fd[4], n_pad, touch_fd = -1;
static uint16_t pad;                      // RETRO_DEVICE_ID_JOYPAD_* 비트
static int f_held, f_combo, hat_x, hat_y;
// Suppress only buttons carried out of a modal, not subsequent presses or the stick.
static uint16_t resume_mask;
static int state_shortcut, pause_active;
static double f_t0;
static int16_t stick[4];                  // 왼쪽 x y, 오른쪽 x y
#include "stick-calibration.h"
#include "tilt.h"
#include "button-map.h"
static struct map_state map_controls={.config={{16,17,8,0,9,1,10,11,12,13,3,2,14,15}}};
static struct mapped_input mapped;
static int16_t before_cal[4];
static int diagnostic_enabled;
#include "keyboard.h"
static struct stick_axis st_rng[4][4];
static int st_calibrated[4];
// evdev reports only changed axes. Keep X and Y together even if another
// controller moves while the built-in stick is held.
static int16_t pad_axes[4][4], pad_uncal[4][4];
static int onboard_pad=-1;
static int board_type, right_off, block_right[4];
static void set_pad_layout(int k,const char *name) {
    int builtin=!strcmp(name,PEEL_STICK_PAD);
    if(builtin)onboard_pad=k;
    // Some single-stick pads advertise RX/RY without a physical right stick.
    // Invalid ranges exclude these axes from startup, live events and resync.
    block_right[k]=right_off || (board_type==STICK_SINGLE && builtin);
    if(block_right[k])st_rng[k][2]=st_rng[k][3]=(struct stick_axis){0};
}
static int disable_right_binding(void) {
    if(right_off)return 1;
    if(board_type!=STICK_SINGLE)return 0;
    for(int k=0;k<n_pad;k++)
        if(st_rng[k][2].max>st_rng[k][2].min && st_rng[k][3].max>st_rng[k][3].min)return 0;
    return 1;
}
static void sample_axis(int k,int a,int value) {
    int calibrated=a<2 && st_calibrated[k];
    pad_axes[k][a]=stick_scale(st_rng[k][a],value,calibrated);
    pad_uncal[k][a]=calibrated?stick_scale(st_rng[k][a],value,0):pad_axes[k][a];
}
static int builtin_priority_used;
static void publish_sticks(int count) {
    for(int a=0;a<4;a+=2) {
        int preferred;
        int best=stick_source(pad_axes,count,a,onboard_pad,
                              map_controls.deadzone_pct,&preferred);
        // Remember only the arbitration decision for this poll. Never
        // record device names or the secondary controller's position.
        if(a==0) {
            builtin_priority_used=preferred;
        }
        for(int i=a;i<a+2;i++) {
            stick[i]=best<0?0:pad_axes[best][i];
            before_cal[i]=best<0?0:pad_uncal[best][i];
        }
    }
}
static int t_down, t_x, t_y, t_slot, t_minx, t_maxx = 1023, t_miny, t_maxy = 767;
static long frame_no;
#include "top-touch.h"
#define TB(a, b) ((a)[(b) / (8 * sizeof(long))] >> ((b) % (8 * sizeof(long))) & 1)
static int key_bit(int code) {
    switch (code) {
    case BTN_SOUTH: return 0; case BTN_WEST: return 1; case BTN_SELECT: return 2; case BTN_START: return 3;
    case BTN_DPAD_UP: return 4; case BTN_DPAD_DOWN: return 5; case BTN_DPAD_LEFT: return 6; case BTN_DPAD_RIGHT: return 7;
    case BTN_EAST: return 8; case BTN_NORTH: return 9; case BTN_TL: return 10; case BTN_TR: return 11;
    case BTN_TL2: return 12; case BTN_TR2: return 13; case BTN_THUMBL: return 14; case BTN_THUMBR: return 15;
    }
    return -1;
}
static void input_open(void) {
    const char *want_touch = envs("BANANA_TOUCH", PEEL_BOTTOM_BUS);
    DIR *d = opendir("/dev/input"); struct dirent *e;
    while (d && (e = readdir(d))) {
        if (strncmp(e->d_name, "event", 5)) continue;
        char p[300]; snprintf(p, sizeof p, "/dev/input/%s", e->d_name);
        int fd = open(p, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long keys[KEY_MAX / (8 * sizeof(long)) + 1] = {0}, ab[ABS_MAX / (8 * sizeof(long)) + 1] = {0};
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys); ioctl(fd, EVIOCGBIT(EV_ABS, sizeof ab), ab);
        char name[80] = ""; ioctl(fd, EVIOCGNAME(sizeof name), name);
        if (TB(ab, ABS_MT_POSITION_X) && TB(ab, ABS_MT_POSITION_Y)) {
            char sp[300], rp[4096] = ""; snprintf(sp, sizeof sp, "/sys/class/input/%s/device", e->d_name);
            if (!realpath(sp, rp)) rp[0] = 0;
            if (touch_fd < 0 && strstr(rp, want_touch)) {
                struct input_absinfo ax = {0}, ay = {0};
                ioctl(fd, EVIOCGABS(ABS_MT_POSITION_X), &ax); ioctl(fd, EVIOCGABS(ABS_MT_POSITION_Y), &ay);
                if (ax.maximum > ax.minimum) { t_minx = ax.minimum; t_maxx = ax.maximum; }
                if (ay.maximum > ay.minimum) { t_miny = ay.minimum; t_maxy = ay.maximum; }
                ioctl(fd, EVIOCGABS(ABS_X), &ax); ioctl(fd, EVIOCGABS(ABS_Y), &ay); t_x = ax.value; t_y = ay.value;
                touch_fd = fd; say("터치: %s (%s) %d..%d x %d..%d", p, name, t_minx, t_maxx, t_miny, t_maxy);
                continue;
            }
            if (PEEL_TOP_DEVICE(rp, want_touch) && top_touch_open(fd, rp)) { say("Upper touchscreen: %s (%s)", p, name); continue; }
        } else if (TB(keys, BTN_SOUTH) && n_pad < 4) {
            // 패드: 읽기만 한다 (EVIOCGRAB 안 함: bananad 가 같은 장치에서 덮개/전원/음량을 읽는다)
            static const int axes[4] = {ABS_X, ABS_Y, ABS_RX, ABS_RY};
            int initial[4]={0};
            for (int a = 0; a < 4; a++) {
                struct input_absinfo ai = {0};
                if (TB(ab, axes[a]) && ioctl(fd, EVIOCGABS(axes[a]), &ai) == 0 && ai.maximum > ai.minimum) {
                    st_rng[n_pad][a].min = ai.minimum;
                    st_rng[n_pad][a].max = ai.maximum;
                    initial[a]=ai.value;
                }
            }
            set_pad_layout(n_pad,name);
            st_calibrated[n_pad] = onboard_pad==n_pad && stick_load(PEEL_STICK_PATH,st_rng[n_pad]);
            for(int a=0;a<4;a++)sample_axis(n_pad,a,initial[a]);
            publish_sticks(n_pad+1);
            unsigned long down[KEY_MAX / (8 * sizeof(long)) + 1] = {0};
            ioctl(fd, EVIOCGKEY(sizeof down), down);      // 메뉴에서 누른 채 들어온 버튼
            for (int c = BTN_SOUTH; c <= BTN_DPAD_RIGHT; c++) if (TB(down, c) && !(block_right[n_pad] && c==BTN_THUMBR)) { int b = key_bit(c); if (b >= 0) pad |= 1u << b; if (c == BTN_MODE) f_held = 1; }
            pad_fd[n_pad++] = fd; say("패드: %s (%s)", p, name);
            continue;
        }
        close(fd);
    }
    if (d) closedir(d);
}
static uint16_t pad_hit; static int t_tap;   // presses / touch-downs seen since the menu last looked (a tap during a redraw must not vanish)
static void set_bit(int b, int v) { if (v) { pad |= 1u << b; pad_hit |= 1u << b; } else { pad &= ~(1u << b); resume_mask &= ~(1u << b); } }
static int capture_state_key(int code,int pressed) {
    if (!pressed || !f_held || pause_active || (code!=BTN_TL && code!=BTN_TR)) return 0;
    f_combo=1;
    if (!state_shortcut) state_shortcut=code==BTN_TR?1:2;
    int bit=key_bit(code);
    set_bit(bit,0);
    pad_hit &= ~(1u<<bit);
    return 1;
}
// Rebuild levels after a blocking state operation or a lost evdev packet.
// A snapshot must never synthesize presses, shortcuts or a short F tap.
static int pad_lost[4], pad_resynced;
#ifndef PEEL_PAD_IOCTL
#define PEEL_PAD_IOCTL ioctl
#endif
static void pad_snapshot(int shortcut) {
    const int axes[]={ABS_X,ABS_Y,ABS_RX,ABS_RY,ABS_HAT0X,ABS_HAT0Y};
    pad=pad_hit=0;
    f_held=f_combo=hat_x=hat_y=0;
    memset(pad_axes,0,sizeof pad_axes);
    memset(pad_uncal,0,sizeof pad_uncal);
    for(int k=0;k<n_pad;k++) {
        unsigned long down[KEY_MAX/(8*sizeof(long))+1]={0};
        int fd=pad_fd[k];
        if(PEEL_PAD_IOCTL(fd,EVIOCGKEY(sizeof down),down)>=0) {
            if(TB(down,BTN_MODE))f_held=f_combo=1;
            for(int c=BTN_SOUTH;c<=BTN_DPAD_RIGHT;c++)if(TB(down,c)) {
                if(block_right[k] && c==BTN_THUMBR)continue;
                int bit=key_bit(c);
                if(bit>=0)pad|=1u<<bit;
            }
        }
        for(int a=0;a<6;a++) {
            struct input_absinfo ai={0};
            if(a<4 && st_rng[k][a].max<=st_rng[k][a].min)continue;
            if(PEEL_PAD_IOCTL(fd,EVIOCGABS(axes[a]),&ai)<0)continue;
            if(a<4)sample_axis(k,a,ai.value);
            else if(a==4)hat_x=ai.value;
            else hat_y=ai.value;
        }
    }
    publish_sticks(n_pad);
    // Swallow the physical shortcut shoulder until the next real press. Do
    // not block all movement just because the user is holding a direction.
    if(shortcut==1 || f_held)pad&=~(1u<<11);
    if(shortcut==2 || f_held)pad&=~(1u<<10);
    if(f_held)pad&=~(1u<<14);
    if(tilt.enabled)tilt.blocked=(pad&tilt.button) && (f_held || pause_active || (resume_mask&tilt.button) || shortcut);
    mapped=(struct mapped_input){0};
    map_controls.dx=map_controls.dy=map_controls.rdx=map_controls.rdy=0;
    pad_resynced=1;
}
static void pad_after_state(int shortcut) {
    struct input_event discard[32];
    for(int k=0;k<n_pad;k++) {
        // Devices were opened nonblocking. Ignore shortcuts queued during I/O.
        ssize_t n;
        do { n=read(pad_fd[k],discard,sizeof discard); } while(n>0 || (n<0 && errno==EINTR));
        pad_lost[k]=0;
    }
    state_shortcut=0;
    pad_snapshot(shortcut);
}
#ifdef PEEL_IDLE_HEADER
static void idle_poll(void);
#endif
// Panels off after PEEL_SCREEN_OFF idle minutes, the game goes on. The press that
// lights them does nothing else. Volume keys belong to the system, but its level
// record changes with each of them.
static int woke(void) {
    if(!screen_idle_active(&idle,now()))return 0;
    say("Panels lit");
    return 1;
}
static void idle_step(void) {
    static struct timespec level;
    struct stat st;
    int held=pad || f_held || hat_x || hat_y || t_down || (top_touch_active() && top_touch.down);
    for(int a=0;a<4;a++)held|=abs(stick[a])>16000;
    if(idle.limit>0 && !stat("/run/banana/osd",&st)) {
        if(level.tv_sec && (st.st_mtim.tv_sec!=level.tv_sec || st.st_mtim.tv_nsec!=level.tv_nsec))held=1;
        level=st.st_mtim;
    }
    if(held)woke();
    if(screen_idle_tick(&idle,now(),0))say("Panels off after %.0f idle seconds",idle.limit);
}
static void input_poll(void) {
    int refresh=0,axes_changed=0;
    pad_resynced=0;
    struct input_event ev[32];
    for (int k = 0; k < n_pad; k++) {
        ssize_t n;
        while ((n = read(pad_fd[k], ev, sizeof ev)) > 0)
            for (unsigned i = 0; i < n / sizeof ev[0]; i++) {
                if(ev[i].type==EV_SYN && ev[i].code==SYN_DROPPED) {
                    pad_lost[k]=1;
                    continue;
                }
                if(pad_lost[k]) {
                    if(ev[i].type==EV_SYN && ev[i].code==SYN_REPORT) {
                        pad_lost[k]=0;
                        refresh=1;
                    }
                    continue;
                }
                if(refresh)continue;
                if (ev[i].type == EV_KEY && ev[i].value == 1 && woke()) continue;
                if (ev[i].type == EV_KEY && ev[i].value != 2) {
                    if(block_right[k] && ev[i].code==BTN_THUMBR)continue;
                    int b = key_bit(ev[i].code), v = ev[i].value;
                    if (capture_state_key(ev[i].code,v)) continue;
                    if (tilt.enabled && b>=0 && (1u<<b)==tilt.button)
                        tilt.blocked=v && (f_held || pause_active);
                    if (b >= 0) set_bit(b, v);
                    else if (ev[i].code == BTN_MODE) {
                        // F 만 짧게 눌렀다 떼면 메뉴 (F+음량 = 밝기 는 bananad 가 다른 장치에서 읽으므로, 오래 쥐고 있었으면 메뉴를 열지 않는다)
                        if (v && tilt.enabled && (pad&tilt.button)) tilt.blocked=true;
                        if (v) { f_held = 1; f_combo = 0; f_t0 = now(); }
                        else { if (f_held && !f_combo && now() - f_t0 < 0.5) menu_req = 1; f_held = 0; }
                    }
                    if (f_held && v && ev[i].code != BTN_MODE) {                    // F + 버튼: BananaFront 와 같은 단축키
                        f_combo = 1;
                        if (keyboard_pending() && ev[i].code != BTN_START) continue;
                        switch (ev[i].code) {
                        case BTN_START: manual_quit = 1; quit_req = 1; break;
                        case BTN_SELECT: shot_req = 1; break;
                        case BTN_THUMBR: case BTN_TL2: case BTN_SOUTH:
                            if(!pause_active) {
                                if(ev[i].code==BTN_THUMBR) rec_req=1;
                                else dev_req=ev[i].code==BTN_TL2?1:2;
                                resume_mask|=1u<<b;
                                pad_hit&=~(1u<<b);
                            }
                            break;
                        case BTN_NORTH: menu_req = 1; break;
                        case BTN_TR2: ff_on = !ff_on; say("빨리 감기 %s", ff_on ? "켬" : "끔"); break;
                        case BTN_WEST: overlay_toggle(); pad_hit &= ~(1u << 1); break;
                        case BTN_THUMBL: set_bit(14, 0); screen_fit_next(); break;   // 14 = L3 (core: swap screens), never leak it
                        }
                    }
                } else if (ev[i].type == EV_ABS) {
                    int a = ev[i].code == ABS_X ? 0 : ev[i].code == ABS_Y ? 1 : ev[i].code == ABS_RX ? 2 : ev[i].code == ABS_RY ? 3 : -1;
                    if (a >= 0 && st_rng[k][a].max > st_rng[k][a].min) {
                        sample_axis(k,a,ev[i].value);
                        axes_changed=1;
                    } else if (ev[i].code == ABS_HAT0X) {
                        if (hat_x != ev[i].value) resume_mask &= ~(3u << 6);
                        hat_x = ev[i].value; if (hat_x) pad_hit |= 1u << (hat_x < 0 ? 6 : 7); }
                    else if (ev[i].code == ABS_HAT0Y) {
                        if (hat_y != ev[i].value) resume_mask &= ~(3u << 4);
                        hat_y = ev[i].value; if (hat_y) pad_hit |= 1u << (hat_y < 0 ? 4 : 5); }
                }
            }
    }
    if(refresh)pad_snapshot(state_shortcut);
    else if(axes_changed)publish_sticks(n_pad);
    top_touch_poll();
    if (touch_fd >= 0) {
        ssize_t n;
        while ((n = read(touch_fd, ev, sizeof ev)) > 0)
            for (unsigned i = 0; i < n / sizeof ev[0]; i++) {
                if (ev[i].type != EV_ABS) continue;
                if (ev[i].code == ABS_MT_SLOT) t_slot = ev[i].value;
                else if (t_slot != 0) continue;                    // 첫 손가락만
                else if (ev[i].code == ABS_MT_TRACKING_ID) { t_down = ev[i].value >= 0; if (!t_down) menu_touch_block=0; else if (woke()) menu_touch_block=1; else t_tap = 1; }
                else if (ev[i].code == ABS_MT_POSITION_X) t_x = ev[i].value;
                else if (ev[i].code == ABS_MT_POSITION_Y) t_y = ev[i].value;
            }
    }
    idle_step();
#ifdef PEEL_IDLE_HEADER
    idle_poll();
#endif
}
// 시험용 자동 입력 (headless 와 같은 형식): PEEL_KEYS="프레임:버튼:유지;..." PEEL_AUTO_A="시작:주기". 시작할 때 한 번만 읽는다
// PEEL_KEYS 가 "@파일" 이면 그 파일에서 읽는다(줄바꿈도 구분자). 이름 "T<x>,<y>" = 3DS 아래 화면(320x240) 터치, "FF" = 그 동안 빨리 감기.
// PEEL_CTL=<fifo> 를 주면 실행 중에 한 줄씩 받는다: "K <이름> <프레임수>", "SHOT", "FF 0|1", "QUIT" (시험용. 받은 것은 프레임 번호와 함께 로그에 적는다)
#define NAK 4096
static struct { int id, from, to, x, y; } akeys[NAK]; static int n_akeys, auto_a_from = -1, auto_a_per, n_ffkeys;   // id 16..19 = 왼쪽 스틱 위/아래/왼쪽/오른쪽, 20 = 터치, 21 = 빨리 감기
static int ctl_fd = -1;
static int auto_add(int f, const char *b, int h) {
    static const char *nm[] = {"B", "Y", "SELECT", "START", "UP", "DOWN", "LEFT", "RIGHT", "A", "X", "L", "R", "L2", "R2", "L3", "R3", "SU", "SD", "SL", "SR"};
    if (n_akeys >= NAK) return 0;
    int id = -1, x = 0, y = 0;
    for (int i = 0; i < 20; i++) if (!strcmp(b, nm[i])) id = i;
    if (id < 0 && b[0] == 'T' && sscanf(b + 1, "%d,%d", &x, &y) == 2) id = 20;
    if (id < 0 && !strcmp(b, "FF")) { id = 21; n_ffkeys++; }
    if (id < 0) return 0;
    akeys[n_akeys].id = id; akeys[n_akeys].from = f; akeys[n_akeys].to = f + h; akeys[n_akeys].x = x; akeys[n_akeys].y = y; n_akeys++;
    return 1;
}
static void auto_init(void) {
    const char *k = getenv("PEEL_KEYS"), *aa = getenv("PEEL_AUTO_A"), *ctl = getenv("PEEL_CTL");
    if (k) {
        static char buf[131072];
        if (k[0] == '@') { FILE *f = fopen(k + 1, "r"); size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0; buf[n] = 0; if (f) fclose(f); }
        else snprintf(buf, sizeof buf, "%s", k);
        for (char *sv, *p = strtok_r(buf, ";\r\n", &sv); p; p = strtok_r(NULL, ";\r\n", &sv)) {
            int f, h; char b[16];
            if (sscanf(p, "%d:%15[^:]:%d", &f, b, &h) != 3) continue;
            auto_add(f, b, h);
        }
    }
    if (aa && sscanf(aa, "%d:%d", &auto_a_from, &auto_a_per) != 2) auto_a_from = -1;
    if (ctl) ctl_fd = open(ctl, O_RDONLY | O_NONBLOCK);
}
static int auto_on(int id, int *x, int *y) {
    for (int i = 0; i < n_akeys; i++) if (akeys[i].id == id && frame_no >= akeys[i].from && frame_no < akeys[i].to) { if (x) { *x = akeys[i].x; *y = akeys[i].y; } return 1; }
    return 0;
}
static int auto_stick(int axis) {             // 0 = x, 1 = y
    int v = 0;
    for (int i = 0; i < n_akeys; i++) if (akeys[i].id >= 16 && akeys[i].id < 20 && frame_no >= akeys[i].from && frame_no < akeys[i].to) {
        int d = akeys[i].id - 16;
        if (axis == 1 && d < 2) v = d ? 32767 : -32767;
        if (axis == 0 && d >= 2) v = d == 3 ? 32767 : -32767;
    }
    return v;
}
static uint16_t auto_mask(void) {
    uint16_t m = 0;
    for (int i = 0; i < n_akeys; i++) if (akeys[i].id < 16 && frame_no >= akeys[i].from && frame_no < akeys[i].to) m |= 1u << akeys[i].id;
    if (auto_a_from >= 0 && auto_a_per > 0 && frame_no >= auto_a_from && (frame_no - auto_a_from) % auto_a_per < 6) m |= 1u << 8;
    return m;
}
static int have_auto;
static uint16_t pad_raw(void) {
    uint16_t m = pad;
    if (hat_y < 0) m |= 1 << 4;
    if (hat_y > 0) m |= 1 << 5;
    if (hat_x < 0) m |= 1 << 6;
    if (hat_x > 0) m |= 1 << 7;
    return m;
}
static uint16_t game_buttons(void) { return pad_raw() & ~resume_mask; }
static long rss_kb(void);
#include "diagnostic.h"
#ifdef PEEL_SWAP_HEADER
#include PEEL_SWAP_HEADER
#endif
static void game_input_poll(void) {
    int previous=game_buttons(),touching=game_touch();
    input_poll();
    resume_mask &= pad_raw(); // Also reconcile snapshots after SYN_DROPPED.
    uint16_t buttons=game_buttons();
    if(tilt.enabled)
        tilt_poll((buttons&tilt.button)!=0, f_held || menu_req || pause_active,
                  stick[0],stick[1],now());
    if(f_held || menu_req || pause_active) {
        mapped=(struct mapped_input){0};
        map_controls.dx=map_controls.dy=map_controls.rdx=map_controls.rdy=0;
    }else {
        mapped=map_sticks(&map_controls,buttons,stick[0],stick[1],tilt.enabled?buttons&tilt.button:0,stick[2],stick[3]);
        pointer_touch(&map_controls.pointer,&mapped,game_touch());
        if(diagnostic_enabled)diagnostic_axes(tilt.enabled && (buttons&tilt.button));
    }
#ifdef PEEL_SWAP_HEADER
    swap_button(((mapped.buttons|(have_auto?auto_mask():0))&SWAP_BUTTON)!=0);
#endif
    if(!f_held && !pause_active && !menu_req && ((buttons & ~previous) || (game_touch() && !touching))) {
        uint64_t ts=(uint64_t)(now()*1000000);
        pthread_mutex_lock(&mx);
        meter_input(&meter,ts,frame_no+1);
        pthread_mutex_unlock(&mx);
    }
}
static uint16_t pad_state(void) {
    uint16_t m = game_buttons();
    if (f_held) m = 0;                                        // F 를 누르고 있는 동안은 게임에 버튼을 안 넘긴다
    if (have_auto) m |= auto_mask();
    if (tilt.enabled) m &= ~tilt.button;
    return m;
}
// 터치 위치를 프레임 픽셀로 (3DS 아래 화면 안으로 잘라서). 1 = 됨
#include PEEL_TOUCH_HEADER
static int16_t input_state(unsigned port, unsigned dev, unsigned idx, unsigned id) {
    if (port) return 0;
    if (dev == RETRO_DEVICE_JOYPAD) { uint16_t m = mapped.buttons | (have_auto?auto_mask():0);
#ifdef PEEL_SWAP_HEADER
        m &= ~SWAP_BUTTON;
#endif
        return id == RETRO_DEVICE_ID_JOYPAD_MASK ? (int16_t)m : id < 16 ? (m >> id) & 1 : 0; }
    if (dev == RETRO_DEVICE_ANALOG && idx < 2 && id < 2) { int a = have_auto && idx == 0 ? auto_stick(id) : 0; return a ? (int16_t)a : idx ? (id ? mapped.ry : mapped.rx) : id ? mapped.y : mapped.x; }
    if (dev == RETRO_DEVICE_POINTER) {
        int ax = 0, ay = 0, at = have_auto && auto_on(20, &ax, &ay);
        if (id == RETRO_DEVICE_ID_POINTER_PRESSED) return game_touch() || at;
        // 아래 패널 전체 = 3DS 아래 화면. 코어는 프레임 전체(400x480)를 -0x7fff..0x7fff 로 받는다
        double fx, fy;
        if (at) { int sx, sy, sw, sh; screen_rect(1, &sx, &sy, &sw, &sh); fx = sx + (ax + 0.5) * sw / 320.0; fy = sy + (ay + 0.5) * sh / 240.0; }
        else touch_frame(&fx, &fy);
        double v = id == RETRO_DEVICE_ID_POINTER_X ? (fx + 0.5) / FW : (fy + 0.5) / FH;
        int r = (int)(v * 0xfffe) - 0x7fff;
        return (int16_t)(r ? r : 1);
    }
    return 0;
}

// ---------------------------------------------------------------- libretro 환경
static char sysdir[256], savedir[256];
static struct { char k[64], v[64]; } opts[128]; static int n_opts;
static void opts_load(const char *path) {
    FILE *f = fopen(path, "r"); char line[512];
    while (f && fgets(line, sizeof line, f) && n_opts < 128)
        if (sscanf(line, " %63[^ =] = \"%63[^\"]\"", opts[n_opts].k, opts[n_opts].v) == 2) n_opts++;
    if (f) fclose(f);
    say("코어 설정 %d개 (%s)", n_opts, path);
}
static int log_min = RETRO_LOG_WARN;    // 코어는 DEBUG 까지 다 보낸다 (13분에 3천 줄): 기본은 WARN 부터만 적는다
// The same service stub notices can arrive in pairs on every game
// frame. Keep examples and a count without line-flushing each one to SD.
// Match only these exact stub signatures, never errors or debug sessions.
static unsigned long apt_notices[2];
static unsigned long srv_notices;
static int repeated_notice(const char *message) {
    const char *srv = strstr(message, "] Service.SRV <Warning> core/hle/service/sm/srv.cpp:PublishToSubscriber:");
    if (srv) {
        const char *args = strrchr(srv, ':');
        if (!strcmp(args, ": (STUBBED) called, notification_id=0x216, flags=0\n"))
            return __atomic_add_fetch(&srv_notices, 1, __ATOMIC_RELAXED) > 4;
        return 0;
    }
    const char *p = strstr(message, "] Service.APT <Warning> core/hle/service/apt/apt.cpp:AppletUtility:");
    if (!p) return 0;
    p = strrchr(p, ':');
    if (!p) return 0;
    int kind;
    if (!strcmp(p, ": (STUBBED) called command=0X00000004, input_size=0X00000001, output_size=0X00000001\n")) kind=0;
    else if (!strcmp(p, ": (STUBBED) called command=0X00000007, input_size=0X00000004, output_size=0X00000001\n")) kind=1;
    else return 0;
    return __atomic_add_fetch(&apt_notices[kind], 1, __ATOMIC_RELAXED) > 4;
}
static void core_log(enum retro_log_level l, const char *f, ...) {
    static const char *lv[] = {"DEBUG", "INFO", "WARN", "ERROR"};
#ifdef PEEL_GPU_LOG_PREFIX
    // The core supplies an already formatted line. Retain only the bounded GPU summaries.
    if (l == RETRO_LOG_INFO && log_min == RETRO_LOG_WARN && strstr(f, PEEL_GPU_LOG_PREFIX)) {
        fprintf(logf_, "[libretro INFO] %s", f);
        return;
    }
#endif
    if ((int)l < log_min) return;
    if (l == RETRO_LOG_WARN && log_min == RETRO_LOG_WARN && repeated_notice(f)) return;
    // Azahar passes a complete timestamped line as the format argument.
    // Its contents (including literal percent signs) are already formatted.
    const char *end = f[0] == '[' ? f + 1 + strspn(f + 1, " 0123456789.") : NULL;
    if (end && end > f + 1 && end[0] == ']' && end[1] == ' ') {
        fprintf(logf_, "[libretro %s] %s", lv[l & 3], f);
        return;
    }
    va_list a; va_start(a, f); fprintf(logf_, "[libretro %s] ", lv[l & 3]); vfprintf(logf_, f, a); va_end(a);
}
static int got_frame; static unsigned vid_w, vid_h; static long dupes;
static void video_cb(const void *p, unsigned w, unsigned h, size_t pitch) {
    (void)pitch;
    if (!p) { dupes++; return; }
    got_frame = 1; vid_w = w; vid_h = h;
}
static int new_geom_w, new_geom_h;
static bool stick_role_dirty;
static double ff_core_fps; // the core's own frame rate, for the throttle state
static bool env_cb(unsigned cmd, void *d) {
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_SENSOR_INTERFACE: return tilt_interface(d);
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)d)->log = core_log; return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char **)d = sysdir; return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char **)d = savedir; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return true;
    case RETRO_ENVIRONMENT_GET_FASTFORWARDING:
        if (!d) return false;
        *(bool *)d = ff_active != 0;
        return true;
    case RETRO_ENVIRONMENT_GET_THROTTLE_STATE: {
        // The fast-forward target, so the core can fit its work to it (#27). Rate 0 = no limit.
        static const float factor[]={1.5f,2.0f,3.0f,4.0f};
        struct retro_throttle_state *t=d;
        if (!t) return false;
        t->mode=ff_active?RETRO_THROTTLE_FAST_FORWARD:RETRO_THROTTLE_NONE;
        t->rate=(float)ff_core_fps;
        if (ff_active) t->rate=ff_limit>=0&&ff_limit<4?(float)ff_core_fps*factor[ff_limit]:0.0f;
        return true;
    }
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)d = true; return true;
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: *(unsigned *)d = RETRO_HW_CONTEXT_OPENGLES3; return true;
    case RETRO_ENVIRONMENT_SET_HW_SHARED_CONTEXT: return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned *)d = 2; return true;
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2: case RETRO_ENVIRONMENT_SET_CORE_OPTIONS: case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY: case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS: case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS: case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL: return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)d=stick_role_dirty;
        stick_role_dirty=false;
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = d; v->value = NULL;
        // Virtual C-Stick is independent of physical RX/RY and must never move the pointer.
        if(!strcmp(v->key,"citra_analog_function") &&
           (map_virtual_cstick(&map_controls.config) || map_controls.right_disabled)) {
            v->value=map_virtual_cstick(&map_controls.config)?"c_stick":"touchscreen_pointer";
            return true;
        }
        for (int i = 0; i < n_opts; i++) if (!strcmp(opts[i].k, v->key)) { v->value = opts[i].v; return true; }
        return false; }
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE: say("[msg] %s", ((struct retro_message *)d)->msg); return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY: { struct retro_game_geometry *g = d; new_geom_w = g->base_width; new_geom_h = g->base_height; return true; }
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: { struct retro_system_av_info *a = d; new_geom_w = a->geometry.base_width; new_geom_h = a->geometry.base_height; return true; }
    case RETRO_ENVIRONMENT_SHUTDOWN: quit_req = 1; return true;
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        struct retro_hw_render_callback *h = d;
        say("hw_render type=%d %u.%u depth=%d stencil=%d bottom_left=%d", h->context_type, h->version_major, h->version_minor, h->depth, h->stencil, h->bottom_left_origin);
        if (vk_direct) { if (h->context_type != RETRO_HW_CONTEXT_VULKAN) return false; }
        else if (h->context_type != RETRO_HW_CONTEXT_OPENGLES3 && h->context_type != RETRO_HW_CONTEXT_OPENGLES_VERSION) return false;
        h->get_current_framebuffer = get_fb; h->get_proc_address = get_proc; hw = *h; have_hw = 1; return true; }
    default: return false;
    }
}

static void refresh_stick_role(void) {
    static const char *previous;
    struct retro_variable role={"citra_analog_function",NULL};
    env_cb(RETRO_ENVIRONMENT_GET_VARIABLE,&role);
    int physical_only=!map_virtual_cstick(&map_controls.config);
    const char *mode=pointer_role(&map_controls.pointer,role.value,
                                  physical_only && map_controls.right_disabled,right_off);
    // The core reloads its input bindings on the next retro_run after a role change.
    if(previous && strcmp(previous,mode))stick_role_dirty=true;
    previous=mode;
    if(diagnostic_enabled && !have_auto)
        say("Stick policy zone=%d right=%s",map_controls.deadzone_pct,mode);
}

// ---------------------------------------------------------------- PNG (압축 없이 저장: zlib 을 붙이지 않는다)
static uint32_t crc_tab[256];
static uint32_t crc_upd(uint32_t c, const unsigned char *p, size_t n) {
    if (!crc_tab[1]) for (uint32_t i = 0; i < 256; i++) { uint32_t k = i; for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320u ^ (k >> 1) : k >> 1; crc_tab[i] = k; }
    while (n--) c = crc_tab[(c ^ *p++) & 255] ^ (c >> 8);
    return c;
}
static void png_chunk(FILE *f, const char *type, const unsigned char *d, uint32_t n) {
    unsigned char h[8] = {n >> 24, n >> 16, n >> 8, n, type[0], type[1], type[2], type[3]};
    fwrite(h, 1, 8, f); if (n) fwrite(d, 1, n, f);
    uint32_t c = crc_upd(crc_upd(~0u, h + 4, 4), d, n) ^ ~0u;
    unsigned char t[4] = {c >> 24, c >> 16, c >> 8, c}; fwrite(t, 1, 4, f);
}
// rgba: 아래 줄부터(GL 순서) w*h*4. 위 줄부터 RGB 로 쓴다
static int png_write(const char *path, const unsigned char *rgba, int w, int h) {
    size_t row = 1 + (size_t)w * 3, raw = row * h, nblk = (raw + 65534) / 65535, zn = 2 + raw + nblk * 5 + 4;
    unsigned char *z = malloc(zn); FILE *f = z ? fopen(path, "wb") : NULL;
    if (!f) { free(z); return -1; }
    size_t o = 0, left = raw, col = 0; int y = h - 1; uint32_t s1 = 1, s2 = 0;
    z[o++] = 0x78; z[o++] = 0x01;
    const unsigned char *src = rgba + (size_t)y * w * 4;
    while (left) {
        size_t n = left > 65535 ? 65535 : left;
        z[o++] = left == n; z[o++] = n; z[o++] = n >> 8; z[o++] = ~n; z[o++] = ~n >> 8;
        for (size_t i = 0; i < n; i++) {
            unsigned char v;
            if (col == 0) v = 0; else { size_t c = col - 1; v = src[c / 3 * 4 + c % 3]; }
            if (++col == row) { col = 0; y--; src = rgba + (size_t)(y < 0 ? 0 : y) * w * 4; }
            z[o++] = v; s1 += v; if (s1 >= 65521) s1 -= 65521; s2 += s1; if (s2 >= 65521) s2 -= 65521;
        }
        left -= n;
    }
    z[o++] = s2 >> 8; z[o++] = s2; z[o++] = s1 >> 8; z[o++] = s1;
    unsigned char ih[13] = {w >> 24, w >> 16, w >> 8, w, h >> 24, h >> 16, h >> 8, h, 8, 2, 0, 0, 0};
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    png_chunk(f, "IHDR", ih, 13); png_chunk(f, "IDAT", z, (uint32_t)o); png_chunk(f, "IEND", NULL, 0);
    free(z);
    int failed=ferror(f);
    return fclose(f) || failed ? -1 : 0;
}

// ---------------------------------------------------------------- 화면 저장
static const char *game_path;
// Test probe. Match H records to the top panel's F records by frame number.
static void trace_top_image(int b) {
    static uint32_t *pixels;
    static size_t capacity;
    int x, y, width, height;
    screen_rect(0, &x, &y, &width, &height);
    size_t count = (size_t)width * height;
    if (count > capacity) {
        uint32_t *larger = realloc(pixels, count * sizeof *pixels);
        if (!larger) die("top image probe allocation failed");
        pixels = larger;
        capacity = count;
    }
    double start = now();
    glBindFramebuffer(0x8D40, bufs[b].fbo);
    glReadPixels(x, FH - y - height, width, height, 0x1908, 0x1401, pixels);
    glBindFramebuffer(0x8D40, 0);
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < count; ++i) {
        hash ^= pixels[i] & 0x00ffffff;
        hash *= UINT64_C(1099511628211);
    }
    fprintf(trf, "H %ld %016llx %.3f\n", frame_no, (unsigned long long)hash, (now() - start) * 1000);
}
// 시험(PEEL_SHOT_AT)에서는 PEEL_SHOTS/peel-<프레임>.png, 평소에는 BananaOS 약속대로 /data/screenshots/<게임>-YYMMDD-HHMMSS.png
static void screenshot(int b, int test) {
    const char *dir = envs("PEEL_SHOTS", "/data/screenshots");
    mkdir(dir, 0777);
    char p[600];
    if (test) snprintf(p, sizeof p, "%s/peel-%06ld.png", dir, frame_no);
    else {
        const char *g = strrchr(game_path, '/'); g = g ? g + 1 : game_path;
        const char *dot = strrchr(g, '.'); int gl = dot ? (int)(dot - g) : (int)strlen(g);
        time_t t = time(NULL); struct tm tm; localtime_r(&t, &tm); char ts[32]; strftime(ts, sizeof ts, "%y%m%d-%H%M%S", &tm);
        snprintf(p, sizeof p, "%s/%.*s-%s.png", dir, gl, g, ts);
    }
    unsigned char *px = malloc((size_t)FW * FH * 4);
    if (!px) return;
    read_frame(b, px);
    if (png_write(p, px, FW, FH) == 0) say("화면 저장 %s", p); else say("화면 저장 실패 %s: %s", p, strerror(errno));
    free(px);
}

// ---------------------------------------------------------------- FPS 표시 (F+Y): 위 화면 왼쪽 위에 숫자. 셰이더 없이 가위(scissor) + 지우기로 그린다
static void fps_draw(int v, double rate, double nominal) {
    int k = FW / 200 > 2 ? FW / 200 : 2;
    pthread_mutex_lock(&mx);
    int rows=hud_margin(), cut=top_cut(fit_mode);
    int bar=vk_direct ? vk_hud_bar() : 0;
    pthread_mutex_unlock(&mx);
    bufs[cur].hud_rows=rows;
    if (rows && rows<7*k && rows>=7) k=rows/7;
    // KMS margin labels use panel pixels independently of the core resolution.
    int width=bar?PW:FW-2*cut;
    if(bar) {
        k=PW/200;
        if(7*k>bar) k=bar/7;
    }
    int p = nominal > 0 && rate >= 0 ? (int)(rate / nominal * 100 + 0.5) : -1;
    static struct thermal_reader sensors;
    struct overlay_temps temp={-1,-1};
    if (fps_on>=2) temp=overlay_temperatures(&sensors,"/sys/class/thermal",now());
    // Read the core once per displayed frame, independently of the FPS averaging period.
    unsigned status=scale_status?scale_status():0;
    int graph=fps_on==3?34:0;
    struct overlay_text text;
    // Shorten sensor labels before shrinking the font. Only abbreviate
    // the two primary labels if the full row cannot fit at one pixel.
    for (int compact=0;;++compact) {
        text=overlay_glyphs(v,p,temp,status,compact);
        if(graph)hud_detail(&text,&hud);
        int pixels=4*text.count+graph+4;
        if (pixels*k<=width || (compact && pixels<=width) || compact==2) break;
    }
    int n=text.count;
    while(k>1 && (4*n+graph+4)*k>width)--k;
    int x0=(bar?0:cut)+2*k;
    int yt=bar ? (bar-7*k)/2+k : (rows && rows<8*k?k:2*k)-rows;
    bufs[cur].hud_width=(4*n+graph+3)*k;
    if (vk_direct) {
        if (!ov_begin(0,x0-k,yt-k,(4*(n-1)+5+graph)*k,7*k,bar)) return;
    } else { glBindFramebuffer(0x8D40, bufs[cur].fbo); glEnable(0x0C11); }
#ifdef PEEL_REGION_BEGIN
    if (!vk_direct && !rows) PEEL_REGION_BEGIN(x0-k,FH-(yt+6*k),(4*(n-1)+5+graph)*k,7*k);
#endif
    // Erase the complete band on buffer reuse, including longer previous labels.
    if (rows>=7*k) ov_scissor(0,FH,FW,rows);
    else ov_scissor(x0-k,FH-(yt+6*k),(4*(n-1)+5+graph)*k,7*k);
    ov_color(0,0,0,1); ov_clear();
    ov_color(1, 0.85f, 0.1f, 1);
    for (int d=0;d<n;d++) {
        if (d==text.speed_at) ov_color(0.54f,1,0.84f,1);
        if (d==text.top_at || d==text.bottom_at) {
            if (status&(d==text.top_at?8u:4u)) ov_color(1,0.52f,0.16f,1);
            else ov_color(1,1,1,1);
            // A five-pixel arrowhead uses the spare column on either side of the label.
            int x=x0+4*d*k;
            ov_scissor(x,FH-yt-5*k,k,5*k); ov_clear();
            ov_scissor(x-k,FH-yt-(d==text.top_at?2:4)*k,3*k,k); ov_clear();
            ov_scissor(x-2*k,FH-yt-3*k,5*k,k); ov_clear();
            continue;
        }
        if (text.bottom_at>=0 && d==text.bottom_at+6) ov_color(1,0.85f,0.1f,1);
        if (d==text.cpu_at) ov_color(0.47f,0.82f,1,1);
        if (d==text.gpu_at) ov_color(0.48f,1,0.62f,1);
        uint16_t m=text.glyph[d];
        // Draw a run of identical rows with one clear per contiguous stroke.
        for (int r=0;r<5 && m;) {
            int bits=(m>>(12-r*3))&7, end=r+1;
            while (end<5 && ((m>>(12-end*3))&7)==bits) ++end;
            for (int col=0;col<3;) {
                if (!(bits & (4>>col))) { ++col; continue; }
                int start=col++;
                while (col<3 && (bits & (4>>col))) ++col;
                ov_scissor(x0+(d*4+start)*k,FH-(yt+end*k),(col-start)*k,(end-r)*k);
                ov_clear();
            }
            r=end;
        }
    }
    if(graph)for(int i=0;i<16;i++) {
        int ms=hud.ms[(hud.head+i)%16],height=ms>32?5:1+ms/8;
        ov_color(ms>33?1:0.36f,ms>33?0.4f:0.8f,0.4f,1);
        ov_scissor(x0+(4*n+2*i)*k,FH-(yt+5*k),k,height*k);ov_clear();
    }
    if (vk_direct) { ov_close(); return; }
#ifdef PEEL_REGION_BEGIN
    if (!rows) PEEL_REGION_END();
#endif
    glDisable(0x0C11); glClearColor(0, 0, 0, 1); glBindFramebuffer(0x8D40, 0);
}

// ---------------------------------------------------------------- 메뉴 (F): 게임을 멈추고 두 패널에 그린다
// 그림은 CPU 로 작은 버퍼(게임 프레임과 같은 크기 한 장) 하나에 그리고, 두 패널의 플레인이 게임 그림 대신 그 버퍼를 보여 준다.
// 메뉴를 닫으면 버퍼를 돌려준다 (평소 메모리 0).
#include "font.h"
#include "pmenu.h"
#include "peel_options.h"
#include "pause.h"
#include "vulkan-prompt.h"
static uint32_t button_color(uint32_t c) {
    if(!pm_light)return c;
    switch(c) {
    case 0x121215:return PM_HERO;
    case 0x222328:return PM_PANEL;
    case 0x393a44:return 0xe8e4df;
    case 0xf9f5ec:return PM_INK;
    case 0xffa334:return PM_ACCENT;
    case 0x79dfc2:return 0x00654f;
    case 0xff8270:return 0xab2921;
    default:return PM_DIM;
    }
}
static void button_box(void* ctx,int screen,int x,int y,int w,int h,int r,uint32_t c) {
    (void)ctx;pm_oy=screen*pm_H/2;
    pm_box(x,y,w,h,r,button_color(c),255,0,0);
}
static void button_text(void* ctx,int screen,int x,int y,int size,int w,uint32_t c,const char* s,int align) {
    (void)ctx;pm_oy=screen*pm_H/2;
    char line[512];snprintf(line,sizeof line,"%s",s);
    pm_fit(line,size,1,w);
    pm_row_text(x+w*align/2.,y,align,size,1,button_color(c),line);
}
// What is behind the text of the menu's top page. The page has the shape of the lower panel. Where
// the upper panel has another one, the platform fits the paused frame to that by itself and takes
// from the page only what differs from `plain`. No `frame`: `plain` is a blurred backdrop.
static struct { const unsigned char *frame; const uint32_t *plain; } menu_scene;
static uint32_t *m_px; static uint32_t m_handle, m_fb; static size_t m_size; static int m_pitch;
static int m_make_wh(int w, int h) {
    struct drm_mode_create_dumb c = {.width = w, .height = h, .bpp = 32};
    if (drmIoctl(drm_fd, DRM_IOCTL_MODE_CREATE_DUMB, &c)) return -1;
    m_handle = c.handle; m_size = c.size; m_pitch = c.pitch / 4;
    uint32_t hd[4] = {c.handle}, st[4] = {c.pitch}, of[4] = {0};
    struct drm_mode_map_dumb mp = {.handle = c.handle};
    if (drmModeAddFB2(drm_fd, w, h, DRM_FORMAT_XRGB8888, hd, st, of, &m_fb, 0) || drmIoctl(drm_fd, DRM_IOCTL_MODE_MAP_DUMB, &mp)) return -1;
    m_px = mmap(NULL, m_size, PROT_READ | PROT_WRITE, MAP_SHARED, drm_fd, mp.offset);
    return m_px == MAP_FAILED ? -1 : 0;
}
static int m_row(int j) { return vk_direct ? j : FH - 1 - j; }
#ifdef PEEL_MENU_STAGING
// The panel compositor reads this image on the CPU. Keep the staging area in
// ordinary cached memory. The keyboard still uses m_make_wh for direct scanout.
static int m_menu_wh(int w, int h) {
    m_pitch = w;
    m_size = (size_t)w * h * sizeof(*m_px);
    m_px = mmap(NULL, m_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return m_px == MAP_FAILED ? -1 : 0;
}
#else
#define m_menu_wh m_make_wh
#endif
static int m_make(void) { return m_menu_wh(FW, FH); }
static void m_free(void) {
    if (m_px && m_px != MAP_FAILED) munmap(m_px, m_size);
    if (m_fb) drmModeRmFB(drm_fd, m_fb);
    if (m_handle) { struct drm_mode_destroy_dumb d = {.handle = m_handle}; drmIoctl(drm_fd, DRM_IOCTL_MODE_DESTROY_DUMB, &d); }
    m_px = NULL; m_fb = m_handle = 0;
}
// 좌표는 프레임 픽셀, 위가 0 (버퍼 안에서는 게임 그림처럼 위아래가 뒤집혀 있다)
static void m_rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < FH; j++) { uint32_t *r = m_px + (size_t)m_row(j) * m_pitch; for (int i = x < 0 ? 0 : x; i < x + w && i < FW; i++) r[i] = c; }
}
static const struct glyph *m_glyph(unsigned cp) {
    for (unsigned i = 0; i < sizeof font / sizeof font[0]; i++) if (font[i].cp == cp) return &font[i];
    return &font[0];
}
static unsigned utf8(const char **s) {
    const unsigned char *p = (const unsigned char *)*s; unsigned c = *p++;
    if (c >= 0xE0 && p[0] && p[1]) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
    else if (c >= 0xC0 && p[0]) { c = (c & 31) << 6 | (p[0] & 63); p++; }
    *s = (const char *)p; return c;
}
static int m_textw(const char *s, int k) { int w = 0; while (*s) w += m_glyph(utf8(&s))->adv * k; return w; }
static void m_text(int x, int y, int k, uint32_t c, const char *s) {
    while (*s) {
        const struct glyph *g = m_glyph(utf8(&s));
        for (int r = 0; r < 16; r++) for (int b = 0; b < 16; b++) if (g->rows[r] >> (15 - b) & 1) m_rect(x + b * k, y + r * k, k, k, c);
        x += g->adv * k;
    }
}
static void m_ctext(int cx, int y, int k, uint32_t c, const char *s) { m_text(cx - m_textw(s, k) / 2, y, k, c, s); }

#include "panel-light.h"
#ifdef PEEL_IDLE_HEADER
#include PEEL_IDLE_HEADER
static struct idle_dim dim;
static uint16_t pad_raw(void);
static void idle_poll(void) {
    static int16_t seen[4];
    static uint16_t buttons;
    static int dark;
    if(dim.seconds<=0) return;
    // A held button or a tilted stick is not idle. Small stick noise is.
    // With the screens swapped, the bottom panel shows the main image.
    int active=screens_swapped || pad_raw() || pad_raw()!=buttons || f_held || pause_active || t_down || top_touch.down;
    // The press that lights the panels again is not passed on, but it ends the dimming too.
    active|=dark && !idle.n;
    dark=idle.n;
    buttons=pad_raw();
    for(int i=0;i<4;i++) {
        if(abs(stick[i])>8000 || abs(stick[i]-seen[i])>2000) { active=1; seen[i]=stick[i]; }
    }
    idle_update(&dim,active,now());
}
#endif
// BananaOS 의 음량 스크립트 (음량 키와 설정 화면이 쓰는 것과 같은 것). 돌려주는 값 = % (-1 = 모름)
static int volume(int dir) {
    char cmd[96]; int v = -1;
    snprintf(cmd, sizeof cmd, "/usr/libexec/banana/volume %s 2>/dev/null", dir > 0 ? "up 5" : dir < 0 ? "down 5" : "get");
    FILE *f = popen(cmd, "r"); if (!f) return -1;
    if (fscanf(f, "%d", &v) != 1) v = -1;
    pclose(f); return v;
}
static void stdin_poll(void); static int stdin_on;
#ifdef PEEL_BACKGROUND_SAVE
static void background_save(void);
#endif
#include PEEL_MENU_HEADER
static int battery_pct(void) {
    static const char *n[] = {"battery", "BAT0", "BAT1", "rk817-battery", "cw2015-battery"};
    for (unsigned i = 0; i < sizeof n / sizeof n[0]; i++) {
        char p[96]; int v = -1; snprintf(p, sizeof p, "/sys/class/power_supply/%s/capacity", n[i]);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fscanf(f, "%d", &v) != 1) v = -1;
        fclose(f); if (v >= 0) return v;
    }
    return -1;
}
enum { M_RESUME, M_VOL, M_BRIGHT, M_FIT, M_FPS, M_FF, M_SAVE, M_LOAD, M_RESTART, M_QUIT, M_N, M_ACH = M_N };   // M_ACH: see pause_slot
// State I/O is deferred until all pause-menu buffers have been released.
#include "../state/slots.h"
static int state_action, state_status, state_slot, have_picture;
static struct slot_set slots;
static struct slot_picture saved_picture;
static int slots_ready, undo_selected;
static struct slot_info undo_info;
static void refresh_slots(void) {
    slots_ready=slot_scan(&slots,game_path);
    if (!slot_undo_info(&undo_info,&slots,meter.scale_mode) || !undo_info.bytes) undo_selected=0;
}
enum { STATE_IN_ROOM = -1, STATE_ROOM_CLOSING = -2 };
static const char *state_message(int lang, int code) {
    switch (code) {
    case STATE_ROOM_CLOSING: return pm_pick(lang,"Leaving, retry shortly","방 나가는 중, 잠시 후 재시도","正在离开，请稍后重试","正在離開，請稍後重試");
    case STATE_IN_ROOM: return pm_pick(lang,"Leave room before loading","방에서 나간 뒤 불러오세요","请先离开房间再读取","請先離開房間再讀取");
    case SLOT_BACKUP_FAILED+1: return pm_pick(lang,"Backup failed, load canceled","백업 실패, 불러오기 취소","备份失败，已取消读取","備份失敗，已取消讀取");
    case 8: return pm_pick(lang,"Load via library START","게임 목록에서 START로 복원","请在游戏列表按 START 读取","請在遊戲清單按 START 讀取");
    case 1: return pm_pick(lang, "State saved", "상태 저장 완료", "即时存档已保存", "即時存檔已儲存");
    case 2: return pm_pick(lang, "No state yet", "저장된 상태 없음", "暂无即时存档", "尚無即時存檔");
    case 3: return pm_pick(lang, "Invalid state", "상태 파일 오류", "存档无效", "存檔無效");
    case 4: return pm_pick(lang, "Busy, try again", "잠시 후 다시 시도", "请稍后重试", "請稍後重試");
    case 5: return pm_pick(lang, "Save failed", "저장 실패", "保存失败", "儲存失敗");
    default: return pm_pick(lang, "Unavailable", "사용 불가", "无法使用", "無法使用");
    }
}

#include "state-notice.h"
#include "rec-gl.h"
#include "peel-devices.h"
#include "plugin-notice.h"
#include "../ach/ach-front.h"
#include "pause-tools.h"

// Final check for menu, undo, shortcuts and launch restores, before any backup.
static int block_room_restore(int action) {
    int warning=action==M_LOAD?room_load_warning():0;
    if (!warning) return 0;
    notice_render(1,0,0,1,state_message(notice_language(),warning));
    return 1;
}

// The launcher learns from this mark that the renderer works, and passes on why a game is not on the chosen one.
static void renderer_shown(void) {
    const char *mark=envs("PEEL_RENDERER_MARK",""), *note_id=envs("PEEL_RENDERER_NOTE","");
    if (*mark) unlink(mark);
    if (!*note_id) return;
    const int l=notice_language();
    notice_render(0,0,0,1,
        !strcmp(note_id,"gpu_busy")?pm_pick(l,"GPU busy, using OpenGL","GPU 사용 중, OpenGL로 실행","GPU 正忙，使用 OpenGL","GPU 忙碌中，使用 OpenGL"):
        !strcmp(note_id,"no_driver")?pm_pick(l,"No Vulkan driver, using OpenGL","Vulkan 드라이버 없음, OpenGL로 실행","没有 Vulkan 驱动，使用 OpenGL","沒有 Vulkan 驅動程式，使用 OpenGL"):
        !strcmp(note_id,"arm_driver")?pm_pick(l,"MaliSX2 not available, using Arm driver","MaliSX2를 쓸 수 없어 Arm 드라이버로 실행","MaliSX2 不可用，使用 Arm 驱动","MaliSX2 無法使用，改用 Arm 驅動程式"):
        !strcmp(note_id,"other_kernel")?pm_pick(l,"Vulkan driver does not match, using OpenGL","Vulkan 드라이버 버전이 달라 OpenGL로 실행","Vulkan 驱动不匹配，使用 OpenGL","Vulkan 驅動程式不符，使用 OpenGL"):
        pm_pick(l,"Vulkan did not start, using OpenGL","Vulkan을 켜지 못해 OpenGL로 실행","Vulkan 未能启动，使用 OpenGL","Vulkan 未能啟動，使用 OpenGL"));
}
static void menu_run(void) {
    pm_light = !strcmp(envs("PEEL_THEME","dark"),"light");
    int report = state_status, report_row = state_action;
    state_status = state_action = 0;
    const int korean = !strcmp(envs("PEEL_MENU_LANGUAGE", "en"), "ko");
    const char *ml = envs("PEEL_MENU_LANGUAGE", "en");
    const int lang = korean ? 1 : !strcmp(ml, "zh-cn") ? 2 : !strcmp(ml, "zh-hant") ? 3 : 0;   // the classic menu has Korean and English only
    // 화면 스레드가 올리던 것이 끝나기를 기다린다
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts); ts.tv_sec += 1;
    pthread_mutex_lock(&mx);
    while (b_ready >= 0 || pending > 0) if (pthread_cond_timedwait(&cv, &mx, &ts)) break;
    int src = b_front; b_ready = -1;
    meter_break(&meter);
    int trial=trial_available && !meter.invalid ? meter.phase+1 : 0;
    pthread_mutex_unlock(&mx);
    if (pending > 0 || src < 0) { say("메뉴를 못 엶"); return; }
    // The PeeledOS-style menu at panel resolution; the old 16-pixel menu if the fonts, the buffer or the plane setup fail
    // (or PEEL_MENU_STYLE=classic). Fonts and buffers exist only while the menu is open.
    int hires = strcmp(envs("PEEL_MENU_STYLE", "os"), "classic") && PW > 0 && PH > 0 && !pm_fonts_open(envs("PEEL_MENU_FONTS", "/usr/share/banana"));
    uint32_t *back = NULL, *backdrop = NULL;
    if (hires) {
        back = malloc((size_t)PW * 2 * PH * 4); backdrop = malloc((size_t)PW * 2 * PH * 4);
        if (!back || !backdrop || m_menu_wh(PW, 2 * PH)) { say("menu: no panel-size buffer, classic menu"); m_free(); pm_fonts_close(); free(back); free(backdrop); back = backdrop = NULL; hires = 0; }
    }
    if (!hires && m_make()) { say("메뉴를 못 엶"); m_free(); return; }
    audio_pause(1);
    // 배경: 지금 화면에 있는 게임 그림을 어둡게
    unsigned char *bg = malloc((size_t)FW * FH * 4);
    if (bg) read_frame(src, bg);
    int sel = 0, vol = volume(0), bri = bright(0), redraw = 1, shown_once = 0, done = 0;
    int armed = -1;
    refresh_slots();
    have_picture=0;
    if (report) sel = report_row;
    uint16_t prev = pad_raw(); int ptouch = t_down;
    int k = FW / 400 > 0 ? FW / 400 : 1;
    int tx, ty, tw, th, bx, by, bw, bh; screen_rect(0, &tx, &ty, &tw, &th); screen_rect(1, &bx, &by, &bw, &bh);
    uint32_t *thumb = NULL; enum { THW = 244, THH = 147 };
    struct pm_view pv; memset(&pv, 0, sizeof pv);
    double t_open = now();
    if (hires) {
        thumb = malloc((size_t)THW * THH * 4);
        if (thumb && bg) pm_thumb_make(thumb, THW, THH, bg, FW, FH, tx, ty, tw, th);
        pv.lang = lang; pv.n = M_N + ach_ready(); pv.thumb = thumb && bg ? thumb : NULL; pv.thumb_w = THW; pv.thumb_h = THH;
        const char *g = strrchr(game_path, '/'); g = g ? g + 1 : game_path;
        pm_title(pv.title, getenv("PEEL_MAP_TITLE"), g);
        int mins = (int)(playtime.elapsed / 60);
        if (mins < 60) snprintf(pv.sub, sizeof pv.sub, pm_pick(lang, "Playing for %d min", "이번 플레이 %d분", "本次游玩 %d 分钟", "本次遊玩 %d 分鐘"), mins);
        else snprintf(pv.sub, sizeof pv.sub, pm_pick(lang, "Playing for %d h %d min", "이번 플레이 %d시간 %d분", "本次游玩 %d 小时 %d 分钟", "本次遊玩 %d 小時 %d 分鐘"), mins / 60, mins % 60);
        pv.keys = pm_pick(lang, "F+START Quit · F+SELECT Screenshot · F+R2 Fast-forward · F+Y FPS", "F+START 끝내기 · F+SELECT 화면 저장 · F+R2 빨리 감기 · F+Y FPS",
                          "F+START 退出 · F+SELECT 截图 · F+R2 快进 · F+Y FPS", "F+START 結束 · F+SELECT 截圖 · F+R2 快轉 · F+Y FPS");
        static const char *lt[4][M_N] = {
            {"Resume", "Volume", "Brightness", "Screen fit", "FPS counter", "Fast-forward", "Save state", "Load state", "Restart game", "Quit game"},
            {"계속하기", "음량", "밝기", "화면 맞춤", "FPS 표시", "빨리 감기", "상태 저장", "상태 불러오기", "게임 재시작", "끝내기"},
            {"继续游戏", "音量", "亮度", "画面比例", "FPS 显示", "快进", "即时存档", "读取即时存档", "重新启动游戏", "退出游戏"},
            {"繼續遊戲", "音量", "亮度", "畫面比例", "FPS 顯示", "快轉", "即時存檔", "讀取即時存檔", "重新啟動遊戲", "結束遊戲"}};
        static const char *ht[4][M_N] = {
          {"Back to the game. B or START also closes this menu.",
           "The handheld's volume, in steps of 5%.",
           "Both screens' brightness, in steps of 5%.",
           "How the top screen fills its panel: Aspect keeps the shape, Stretch fills it, Crop trims the sides to fill it, Half-way is in between. F+L3 also cycles it.",
           "Shows frames per second in the top left. F+Y also toggles it.",
           "F+R2 toggles fast-forward. Set the speed limit in Controls.",
           "Left/right selects a slot. Press A twice to save. Keep regular game saves.",
           "Left/right selects a slot. Loading replaces unsaved progress. B cancels.",
           "Start from the title screen without saving. Unsaved progress will be lost. A confirms, B cancels.",
           "Closes the game and goes back to the menu. Progress not saved in the game is lost. F+START also quits."},
          {"게임으로 돌아갑니다. B나 START로도 메뉴를 닫을 수 있습니다.",
           "본체 음량입니다. 좌우로 5%씩 바꿉니다.",
           "두 화면의 밝기를 함께 5%씩 바꿉니다.",
           "위 화면을 패널에 맞추는 방법입니다. 원본은 비율을 지키고, 늘리기는 가득 채우고, 자르기는 양옆을 조금 잘라 채우며, 절반은 그 중간입니다. F+L3으로도 바꿉니다.",
           "왼쪽 위에 초당 프레임 수를 보여 줍니다. F+Y로도 켜고 끕니다.",
           "F+R2로 켜고 끕니다. 입력 탭에서 최대 배속을 설정합니다.",
           "좌우로 슬롯을 고르고 A를 두 번 눌러 저장하세요. 게임 안에서도 저장하세요.",
           "좌우로 슬롯을 고르세요. 불러오면 저장하지 않은 진행이 사라집니다. B로 취소합니다.",
           "저장하지 않고 처음부터 다시 실행합니다. 저장하지 않은 진행은 사라집니다. A로 확인하거나 B로 취소하세요.",
           "게임을 끝내고 메뉴로 돌아갑니다. 게임 안에서 저장하지 않은 진행은 사라집니다. F+START로도 끝냅니다."},
          {"返回游戏。按 B 或 START 也可以关闭此菜单。",
           "掌机音量，每次调整 5%。",
           "同时调整两个屏幕的亮度，每次 5%。",
           "上屏的显示方式：原始比例保持画面形状，拉伸填满屏幕，裁剪切掉两侧以填满，半裁剪介于两者之间。也可按 F+L3 切换。",
           "在左上角显示帧率。也可按 F+Y 开关。",
           "F+R2 开关快进。在输入选项卡中设置速度上限。",
           "左右选择存档位，按两次 A 保存。请同时使用游戏内存档。",
           "左右选择存档位。读取将丢失未保存的进度。按 B 取消。",
           "不保存并重新启动游戏。未保存的进度将丢失。按 A 确认，按 B 取消。",
           "结束游戏并返回主菜单。未在游戏内存档的进度会丢失。也可按 F+START 退出。"},
          {"返回遊戲。按 B 或 START 也可以關閉此選單。",
           "掌機音量，每次調整 5%。",
           "同時調整兩個螢幕的亮度，每次 5%。",
           "上螢幕的顯示方式：原始比例保持畫面形狀，拉伸填滿螢幕，裁切切掉兩側以填滿，半裁切介於兩者之間。也可按 F+L3 切換。",
           "在左上角顯示影格率。也可按 F+Y 開關。",
           "F+R2 開關快轉。在輸入選項中設定速度上限。",
           "左右選擇存檔位，按兩次 A 儲存。請同時使用遊戲內存檔。",
           "左右選擇存檔位。讀取將遺失未儲存的進度。按 B 取消。",
           "不儲存並重新啟動遊戲。未儲存的進度將遺失。按 A 確認，按 B 取消。",
           "結束遊戲並返回主選單。未在遊戲內存檔的進度會遺失。也可按 F+START 結束。"}};
        for (int i = 0; i < M_N; i++) { pv.label[i] = lt[lang][i]; pv.help[i] = ht[lang][i]; pv.stepper[i] = i >= M_VOL && i <= M_FF; }
    }
    int profile=hires && card_open(card_profile);
    if (profile) relaunch_begin(card_profile);
    int mapping=0, advice_open=0;
    struct vulkan_prompt vulkan={0};
    int16_t map_axes[4]={0};
    uint16_t map_buttons=0;
    int details=0, quick=0, pin_status=0;
    struct thermal_reader info_sensors={0};
    struct PeelMotion motion={0};
    struct tool_view tools={0};
    int animating=0;
    int preview_fit=-1,preview_layout=layout_version;
    pv.profile=profile; pv.trial=trial; pv.scale_mode=meter.scale_mode; pv.scale_status=scale_status?scale_status():0;
    card_time(pv.played,sizeof pv.played,(unsigned long long)playtime.elapsed);
    const struct pm_view standard=pv;
    int options=0;
    option_error=0;
    pthread_mutex_lock(&mx); int cut = top_cut(fit_shown); pthread_mutex_unlock(&mx);   // fit cannot change on screen while the menu is up
    int hm = cut + 4 * k > 20 * k ? cut + 4 * k : 20 * k;    // side margin of the help box
    menu_req = 0; pad_hit = 0; t_tap = 0;
    say("메뉴 열림");
    while (!done && !quit_req) {
        if(tools.page==2 && !lobby.field && now()>=tools.next) {
            room_refresh();
            if(tools.row>=tool_count(2)) tools.row=0;
            tools.next=now()+(scanning?.2:.85);
            redraw=1;
        }
        const int count=options?GFX_ROWS:quick?card_count(quick):M_N+(hires && ach_ready());
        const int rh=bh/count, ry0=by+(bh-count*rh)/2;
        if (hires && shown_once && pv.details && now()>=info_sensors.next) {
            struct overlay_temps t=overlay_temperatures(&info_sensors,"/sys/class/thermal",now());
            if (t.cpu!=pv.temperatures.cpu || t.gpu!=pv.temperatures.gpu) redraw=1;
        }
        int old_page=pv.page, old_sel=pv.sel, old_details=pv.details+pv.shortcuts;
        char old_value[48]={0};
        if (redraw && hires && shown_once) memcpy(old_value,pv.value[old_sel],48);
        if (redraw) pv=standard;
        if (redraw && hires) {
            if (!options && !quick) {
                const struct slot_info *info=(sel==M_LOAD && undo_selected)?&undo_info:&slots.item[state_slot];
                pv.help[M_SAVE]=pm_pick(lang,
                    "F + R1 saves to the selected slot immediately, replacing any earlier state.",
                    "F + R1로 선택한 슬롯에 바로 저장합니다. 이전 상태는 덮어씁니다.",
                    "F + R1 立即覆盖所选存档位。","F + R1 立即覆寫所選存檔位。");
                pv.help[M_LOAD]=pm_pick(lang,
                    "F + L1 loads this slot after backup. Left from slot 1 selects Undo.",
                    "F + L1로 백업 후 바로 불러옵니다. 슬롯 1에서 왼쪽을 누르면 되돌릴 수 있습니다.",
                    "F + L1 备份后读取。在位置 1 按左键可撤销。",
                    "F + L1 備份後讀取。在位置 1 按左鍵可復原。");
                for (int j=M_SAVE;j<=M_LOAD;j++) {
                    pv.stepper[j]=1;
                    snprintf(pv.value[j],48,"%s %d / %d",pm_pick(lang,"Slot","슬롯","位置","位置"),state_slot+1,SLOT_COUNT);
                }
                if (undo_selected) {
                    snprintf(pv.value[M_LOAD],48,"%s",pm_pick(lang,"Undo","되돌리기","撤销","復原"));
                    pv.help[M_SAVE]=pm_pick(lang,
                    "F + R1 saves to the selected slot immediately, replacing any earlier state.",
                    "F + R1로 선택한 슬롯에 바로 저장합니다. 이전 상태는 덮어씁니다.",
                    "F + R1 立即覆盖所选存档位。","F + R1 立即覆寫所選存檔位。");
                pv.help[M_LOAD]=pm_pick(lang,
                        "Return to the point before your last load. Current progress will be lost.",
                        "직전 불러오기 전으로 돌아갑니다. 현재 진행 상황은 사라집니다.",
                        "返回上次读取前的状态。当前进度将丢失。","回到上次讀取前的狀態。目前進度將遺失。");
                }
                if (sel==M_SAVE || sel==M_LOAD) {
                    pv.thumb=slot_picture_read(info,&saved_picture)?saved_picture.pixels:NULL;
                    snprintf(pv.sub,sizeof pv.sub,"%s",info->bytes?info->date:
                             pm_pick(lang,"Empty slot","빈 슬롯","空存档位","空存檔位"));
                }
            }
            if (armed == M_SAVE && slots.item[state_slot].bytes) pv.label[M_SAVE] = pm_pick(lang, "Confirm overwrite", "덮어쓰기 확인", "确认覆盖", "確認覆蓋");
            if (armed==M_SAVE && !slots.item[state_slot].bytes)
                pv.label[M_SAVE]=pm_pick(lang,"Confirm save","저장 확인","确认保存","確認儲存");
            if (armed == M_LOAD) pv.label[M_LOAD] = pm_pick(lang, "Confirm load", "불러오기 확인", "确认读取", "確認讀取");
            if (armed==M_RESTART) pv.label[M_RESTART]=pm_pick(lang,
                "Restart without saving?", "저장하지 않고 재시작할까요?", "不保存并重启？", "不儲存並重啟？");
            if (report) pv.label[sel] = state_message(lang, report);
            if (report==STATE_IN_ROOM) pv.help[M_LOAD]=pm_pick(lang,
                "Open Display & tools, then Local wireless and Leave room. You can still save.",
                "화면 및 도구의 근거리 통신 탭에서 방 나가기를 선택하세요. 저장은 가능합니다.",
                "在显示与工具的本地联机中选择离开房间。仍可保存。","在顯示與工具的本機連線中選擇離開房間。仍可儲存。");
            pv.sel = sel; pv.battery = battery_pct();
            time_t tt = time(NULL); struct tm lt; localtime_r(&tt, &lt); strftime(pv.clock, sizeof pv.clock, "%H:%M", &lt);
            const char *fit = fit_pick == FIT_16_10 ? "16:10" : fit_pick == FIT_STRETCH ? pm_pick(lang, "Stretch", "늘리기", "拉伸", "拉伸") : fit_pick == FIT_CROP ? pm_pick(lang, "Crop", "자르기", "裁剪", "裁切")
                            : fit_pick == FIT_HALF ? pm_pick(lang, "Half-way", "절반", "半裁剪", "半裁切") : pm_pick(lang, "Aspect", "원본", "原始比例", "原始比例");
            const char *on = pm_pick(lang, "On", "켬", "开", "開"), *off = pm_pick(lang, "Off", "끔", "关", "關");
            if (vol >= 0) snprintf(pv.value[M_VOL], 48, "%d%%", vol); else snprintf(pv.value[M_VOL], 48, "-");
            if (bri >= 0) snprintf(pv.value[M_BRIGHT], 48, "%d%%", bri); else snprintf(pv.value[M_BRIGHT], 48, "-");
            snprintf(pv.value[M_FIT], 48, "%s", fit);
            snprintf(pv.value[M_FPS], 48, "%s", fps_on ? on : off);
            snprintf(pv.value[M_FF], 48, "%s  %s%s", ff_on ? on : off,
                     ff_limit==4?pm_pick(lang,"Unlimited","무제한","无限制","無限制"):ff_caps[ff_limit],
                     ff_limit==4?"":"×");
            if (!shown_once) {                                  // the blurred game does not change: made once
                pm_bg(backdrop, PW, 0, PW, PH, bg, FW, FH, tx, ty, tw, th); pm_bg(backdrop, PW, PH, PW, PH, bg, FW, FH, bx, by, bw, bh);
            }
            double t_draw = now();
            pv.page=options?PAGE_GRAPHICS:quick?quick:PAGE_PAUSE;
            pv.details=details || !bg || armed >= 0 || (!pv.page && (sel==M_SAVE || sel==M_LOAD));
            pv.shortcuts=details==2 && armed<0 && (pv.page || (sel!=M_SAVE && sel!=M_LOAD));
            if (profile) pv.changed=relaunch_count();
            if (options) gl_options_view(&pv,lang,1);
            if (quick) card_quick_view(&pv);
            if (profile && !quick && !options) {
                struct card_row r;
                card_get(1,lang,&r);
                pv.label[M_FIT]=r.label;
                snprintf(pv.value[M_FIT],48,"%s",card_live_value(1,fit_pick,lang));
                card_get(4,lang,&r);
                pv.label[M_FPS]=r.label;
                snprintf(pv.value[M_FPS],48,"%s",card_live_value(4,fps_on,lang));
            }
            if (pv.page==PAGE_PAUSE) {
                pv.label[M_BRIGHT]=pm_pick(lang,"Display & tools","화면 및 도구","显示与工具","顯示與工具");
                pv.help[M_BRIGHT]=pm_pick(lang,"Adjust screens, manage local wireless or open media tools.","화면 설정, 근거리 통신, 미디어 도구를 엽니다.","显示设置、本地联机和媒体工具。","顯示設定、本機連線和媒體工具。");
                pv.stepper[M_BRIGHT]=0;
                snprintf(pv.value[M_BRIGHT],48,"%s",pm_pick(lang,"Open","열기","打开","開啟"));
                if (ach_ready()) {
                    pv.label[M_ACH]=pm_pick(lang,"Achievements","업적","成就","成就");
                    pv.help[M_ACH]=pm_pick(lang,"See this game's achievements and what you have unlocked.","이 게임의 업적과 달성 현황을 봅니다.","查看本游戏的成就和达成情况。","查看本遊戲的成就和達成情況。");
                    ach_menu_count(pv.value[M_ACH],48,lang);
                }
            }
            if (pv.page==PAGE_PAUSE) pv.help[M_FIT]=fit_help(fit_pick,lang);
            if (pv.page==PAGE_QUICK) pv.help[1]=fit_help(fit_pick,lang);
            if (vert_status && (pv.page==PAGE_PAUSE || pv.page==PAGE_QUICK)) {
                const int row=pv.page==PAGE_PAUSE ? M_FIT : 1;
                pv.stepper[row]=0;
                if (pv.page) pv.blocked[row]=BLOCK_VERT;
                snprintf(pv.value[row],48,"Vert+ %s",vert_active>0 ? "4:3" : "5:3");
                pv.help[row]=pm_pick(lang,"Disable Vert+ in Advanced and restart to change the fit.",
                    "고급 설정에서 시야 확장을 끄고 다시 실행하면 변경할 수 있습니다.",
                    "在高级设置中关闭视野扩展，重启后可调整。","在進階設定中關閉視野擴展，重新啟動後即可調整。");
            }
            if (quick==PAGE_QUICK && card_key(quick,sel)==QUICK_SCALE && option_error && !card_scale_ready())
                pv.notice=pm_pick(lang,"Set 1× or higher","1배 이상에서 사용","请设为 1× 或更高","請設為 1× 或更高");
            else if (option_error || pin_status<0) pv.notice=pm_pick(lang,"Save failed","저장 실패","保存失败","儲存失敗");
            else if (pin_status) pv.notice=pm_pick(lang,"Scene pinned","장면 기록됨","已记录画面","已記錄畫面");
            if (pv.details && preview_fit>=0) {
                pm_bg(backdrop,PW,0,PW,PH,bg,FW,FH,tx,ty,tw,th);
                preview_fit=-1;
            }
            const int preview_mode=vert_status ? fit_mode : fit_pick;
            if (!pv.details && (preview_fit!=preview_mode || preview_layout!=layout_version)) {
                int dx,dy,dw,dh;
                panel_rect(0,&dx,&dy,&dw,&dh);
                card_preview(backdrop,PW,PH,bg,FW,FH,th,top_cut(preview_mode),dx,dy,dw,dh);
                border_preview(backdrop,dy,dh);
                preview_fit=preview_mode; preview_layout=layout_version;
            }
            int cue=0;
            if (shown_once && profile) {
                if (option_error || pin_status<0) cue=CARD_ERROR;
                else if (pv.page!=old_page) cue=pv.page==PAGE_PAUSE?CARD_BACK:CARD_SELECT;
                else if (pv.details+pv.shortcuts!=old_details) cue=CARD_SELECT;
                else if (pin_status || (old_sel==sel && strcmp(old_value,pv.value[sel]))) cue=CARD_SAVED;
                else if (old_sel!=sel) cue=CARD_MOVE;
            }
            play_card_cue(cue==CARD_SAVED && pv.page==PAGE_SYSTEM && sel==5?CARD_MOVE:cue);
            if (pv.details) pv.temperatures=overlay_temperatures(&info_sensors,"/sys/class/thermal",now());
            if(mapping) {
                pm_px=back;pm_pitch=pm_W=PW;pm_H=2*PH;pm_X=PH/480.;
                struct map_painter painter={NULL,button_box,button_text,PW};
                map_game_draw(painter,lang,pad_raw(),stick);
                pm_oy=0;
            }else pm_draw(back, PW, PW, PH, backdrop, &pv);
            // Quick already displays the explanation in the lower help box.
            if (!pv.details && !vert_status && pv.page==PAGE_PAUSE && sel==M_FIT) {
                fit_caption(fit_pick,lang);
            }
            if (report && !pv.page && report_row==M_SAVE && report==1) {
                pm_oy=0;
                pm_box(213,9,214,40,10,PM_PANEL,255,0,0);
                card_center(320,18,17,1,PM_ACCENT,state_message(lang,1));
            }
            if(tools.page) tools_draw(&tools,lang);
            if(advice_open)card_advice_panel(lang);
            if(vulkan.open) {
                struct map_painter painter={NULL,button_box,button_text,PW};
                vulkan_draw(painter,lang,VULKAN_GAME,back+(size_t)PW*PH,PH);
                pm_oy=0;
            }
            for (int y = 0; y < 2 * PH; y++) memcpy(m_px + (size_t)y * m_pitch, back + (size_t)y * PW, (size_t)PW * 4);
            int64_t stamp=(int64_t)(now()*1000);
            peel_aim(&motion,56+DISPLAY_TAB_WIDTH*card_tab_id(pv.page),card_row_y(pv.page,pv.n,sel)+(card_row_h(pv.page,pv.n,sel)-23)/2,stamp,card_animations_enabled());
            animating=(mapping||tools.page||advice_open||vulkan.open)?0:pause_cursor(&motion,back,m_px,m_pitch,stamp);
            menu_scene.frame=pv.details?NULL:bg; menu_scene.plain=backdrop;
            int menu_result=platform_menu_present(1,shown_once,0);
            if (shown_once) say("menu redrawn in %.0f ms", (now() - t_draw) * 1000);
            if (!shown_once) {
                if (menu_result) {                   // the planes refused: classic menu from here on
                    m_free(); pm_fonts_close(); hires = 0; quick=0; sel=0;
                    free(back); free(backdrop); back = backdrop = NULL; menu_scene.frame=NULL; menu_scene.plain=NULL;
                    if (m_make()) { say("메뉴를 못 엶"); done = 1; continue; }
                    redraw = 1; continue;
                }
                shown_once = 1; say("menu drawn at %dx%d in %.0f ms", PW, PH, (now() - t_open) * 1000);
                input_poll(); pad_hit = 0; t_tap = 0; prev = pad_raw(); ptouch = t_down;   // input from before the menu was visible is dropped
            }
            const char *dump = getenv("PEEL_MENU_DUMP");                 // 시험용: 메뉴 그림을 PNG 로 (두 패널, 위가 위)
            if (dump) {
                unsigned char *t = malloc((size_t)PW * PH * 2 * 4);
                for (int y = 0; t && y < 2 * PH; y++) for (int x = 0; x < PW; x++) { uint32_t v = back[(size_t)y * PW + x]; unsigned char *o = t + ((size_t)(2 * PH - 1 - y) * PW + x) * 4; o[0] = v >> 16; o[1] = v >> 8; o[2] = v; }
                if (t) png_write(dump, t, PW, 2 * PH);
                free(t);
            }
            redraw = 0;
        }
        if (redraw) {
            for (int y = 0; y < FH; y++) { uint32_t *r = m_px + (size_t)y * m_pitch; const unsigned char *b = bg ? bg + (size_t)y * FW * 4 : NULL;
                for (int x = 0; x < FW; x++) r[x] = b ? (b[x * 4] / 4) << 16 | (b[x * 4 + 1] / 4) << 8 | (b[x * 4 + 2] / 4) : 0; }
            m_rect(tx + tw / 2 - 70 * k, ty + th / 2 - 62 * k, 140 * k, 94 * k, 0x181818);
            m_rect(tx + hm, ty + th - 70 * k, tw - 2 * hm, 66 * k, 0x181818);
            m_ctext(tx + tw / 2, ty + th / 2 - 52 * k, 3 * k, 0xFFD21C, "Peel");
            m_ctext(tx + tw / 2, ty + th / 2 - 2 * k, 2 * k, 0xFFFFFF, options ? "GLES + Mods" : korean ? "일시정지" : "Paused");
            m_ctext(tx + tw / 2, ty + th - 62 * k, k, 0xC0C0C0, korean ? "F+START 끝내기   F+SELECT 화면 저장" : "F+START Quit   F+SELECT Screenshot");
            m_ctext(tx + tw / 2, ty + th - 44 * k, k, 0xC0C0C0, option_error ? "Save failed" : options ? (korean ? "다음 실행 시 적용" : "Applies on relaunch") : (korean ? "X 그래픽 및 모드" : "X Graphics & mods"));
            m_ctext(tx + tw / 2, ty + th - 22 * k, k, 0x909090, korean ? "위아래 선택  좌우 조절  A 확인  B 닫기" : "Up/Down Select  Left/Right Adjust  A OK  B Back");
            if (options) gl_options_view(&pv,lang,0);
            for (int i = 0; i < count; i++) {
                char t[128];
                if (options) snprintf(t,sizeof t,"%s  %s",pv.label[i],pv.value[i]);
                else if (i == M_RESUME) snprintf(t, sizeof t, korean ? "계속하기" : "Resume");
                else if (i == M_VOL) { if (vol >= 0) snprintf(t, sizeof t, korean ? "음량  < %d%% >" : "Volume  < %d%% >", vol); else snprintf(t, sizeof t, korean ? "음량  < >" : "Volume  < >"); }
                else if (i == M_BRIGHT) { if (bri >= 0) snprintf(t, sizeof t, korean ? "밝기  < %d%% >" : "Brightness  < %d%% >", bri); else snprintf(t, sizeof t, korean ? "밝기  < >" : "Brightness  < >"); }
                else if (i == M_FIT) snprintf(t, sizeof t, korean ? "화면  < %s >" : "Screen  < %s >", fit_pick == FIT_16_10 ? "16:10" : fit_pick == FIT_STRETCH ? (korean ? "늘리기" : "Stretch") : fit_pick == FIT_CROP ? (korean ? "자르기" : "Crop") : fit_pick == FIT_HALF ? (korean ? "절반" : "Half-way") : (korean ? "원본" : "Aspect"));
                else if (i == M_FPS) snprintf(t, sizeof t, korean ? "FPS 표시  < %s >" : "FPS  < %s >", fps_on ? (korean ? "켬" : "On") : (korean ? "끔" : "Off"));
                else if (i == M_FF) snprintf(t, sizeof t, korean ? "빨리 감기  < %s >" : "Fast-forward  < %s >", ff_on ? (korean ? "켬" : "On") : (korean ? "끔" : "Off"));
                else if (i == M_SAVE || i == M_LOAD) {
                    const char* text = i == M_SAVE ? "Save state" : "Load state";
                    if (armed == i) text = i == M_SAVE ? "Confirm save" : "Confirm load";
                    if (report && i == sel) text = state_message(0, report);
                    if (i==M_LOAD && undo_selected) snprintf(t,sizeof t,"%s < Undo >",text);
                    else snprintf(t, sizeof t, "%s < %d/5 >", text, state_slot+1);
                }
                else if (i==M_RESTART) snprintf(t,sizeof t,"%s",armed==i ?
                    (korean?"저장 없이 재시작?":"Restart without saving?"):(korean?"게임 재시작":"Restart game"));
                else snprintf(t, sizeof t, korean ? "끝내기" : "Quit");
                int y = ry0 + i * rh;
                m_rect(bx + 16 * k, y + 2 * k, bw - 32 * k, rh - 4 * k, i == sel ? 0xFFD21C : 0x303030);
                int scale = rh >= 36 * k ? 2 * k : k;
                m_ctext(bx + bw / 2, y + (rh - 16 * scale) / 2 + k, scale, i == sel ? 0x101010 : 0xF0F0F0, t);
            }
            platform_menu_present(0,shown_once,0);
            if (!shown_once) { shown_once = 1; input_poll(); pad_hit = 0; t_tap = 0; prev = pad_raw(); ptouch = t_down; }
            const char *dump = getenv("PEEL_MENU_DUMP");                 // 시험용: 메뉴 그림을 PNG 로
            if (dump) {
                unsigned char *t = malloc((size_t)FW * FH * 4);
                for (int y = 0; t && y < FH; y++) for (int x = 0; x < FW; x++) { uint32_t v = m_px[(size_t)y * m_pitch + x]; unsigned char *o = t + ((size_t)y * FW + x) * 4; o[0] = v >> 16; o[1] = v >> 8; o[2] = v; }
                if (t) png_write(dump, t, FW, FH);
                free(t);
            }
            redraw = 0;
        }
        struct pollfd pf_[6]; int np = 0;
        for (int i = 0; i < n_pad; i++) pf_[np++] = (struct pollfd){pad_fd[i], POLLIN, 0};
        if (touch_fd >= 0) pf_[np++] = (struct pollfd){touch_fd, POLLIN, 0};
        poll(pf_, np, hires && animating?17:100);
        if (hires && animating) {
            animating=pause_cursor(&motion,back,m_px,m_pitch,(int64_t)(now()*1000));
            platform_menu_present(1,shown_once,1);
        }
        input_poll();
        if (stdin_on) stdin_poll();
#ifdef PEEL_BACKGROUND_SAVE
        background_save();
#endif
        uint16_t now_ = pad_raw(), down = pad_resynced ? 0 : (uint16_t)((now_ & ~prev) | pad_hit); prev = now_; pad_hit = 0;
        int act = 0, adj = 0, previous_row = sel;
        int tapped=t_tap || (t_down && !ptouch);
        ptouch=t_down;
        t_tap=0;
        if(vulkan.open) {
            int x=-1,y=-1;
            if(tapped && t_maxx>t_minx && t_maxy>t_miny) {
                x=(t_x-t_minx)*640/(t_maxx-t_minx);
                y=(t_y-t_miny)*480/(t_maxy-t_miny);
            }
            int answer=menu_req || (down&8)?-1:vulkan_answer(down,x,y);
            menu_req=0;
            if(answer) {
                vulkan.open=0;
                if(answer>0) option_error=!card_adjust(CARD_API,vulkan.step);
                else play_card_cue(CARD_BACK);
                redraw=1;
            }
            continue;
        }
        if(tools.page) {
            int x=-1,y=-1;
            if(tapped && t_maxx>t_minx && t_maxy>t_miny) {
                x=(t_x-t_minx)*640/(t_maxx-t_minx);
                y=(t_y-t_miny)*480/(t_maxy-t_miny);
            }
            if(menu_req) { menu_req=0; done=1; continue; }
            if(tools.page==ACH_PAGE) down|=ach_menu_repeat(now_,now());
            if(down || tapped) {
                done=tools_event(&tools,down,x,y);
                play_card_cue(tools.page?CARD_MOVE:CARD_BACK);
                redraw=1;
            }
            continue;
        }
        if(mapping) {
            int x=-1,y=-1;
            if(tapped && t_maxx>t_minx && t_maxy>t_miny) {
                x=(t_x-t_minx)*640/(t_maxx-t_minx);
                y=(t_y-t_miny)*480/(t_maxy-t_miny);
            }
            if(menu_req){down=1;menu_req=0;}
            int old_camera=map_virtual_cstick(&map_controls.config),old_dpad=map_controls.config.target[1];
            int result=map_game_event(down,x,y,&map_controls.config);
            if(result==3 && (old_dpad!=map_controls.config.target[1] || old_camera!=map_virtual_cstick(&map_controls.config)))refresh_stick_role();
            if(result) {
                mapping=0;
                map_controls.wait_neutral=1;
                play_card_cue(result==3?CARD_SAVED:CARD_BACK);
            }else if(down || tapped)play_card_cue(CARD_MOVE);
            redraw=result || tapped || down || memcmp(map_axes,stick,sizeof map_axes) || now_!=map_buttons;
            memcpy(map_axes,stick,sizeof map_axes);map_buttons=now_;
            continue;
        }
        if (menu_req || (down & (1<<3))) { menu_req=0; done=1; continue; }
        if(advice_open) {
            if(tapped || (down & (1 | (1<<8)))) {
                advice_open=0;redraw=1;play_card_cue(CARD_BACK);
            }
            continue;
        }
        int page=options?PAGE_GRAPHICS:quick?quick:PAGE_PAUSE;
        int target=-1, footer=0, touch_row=-1, side=0;
        if (tapped && hires && t_maxx>t_minx && t_maxy>t_miny) {
            // The menu covers the entire LCD, even when a game has a letterbox.
            double x=(t_x-t_minx)*640.0/(t_maxx-t_minx);
            double y=(t_y-t_miny)*480.0/(t_maxy-t_miny);
            target=card_tab(x,y);
            if(!profile && target==PAGE_VIDEO)target=card_fallback();
            if(target<0)target=card_section_hit(page,x,y);
            footer=card_footer(x,y);
            touch_row=card_hit(page,x,y,pv.n,&side);
            if (pm_hit_foot(x,y)==-2) down|=1;
            if (pm_hit_foot(x,y)==-3) down|=1<<8;
        }
        if (hires && !page && profile && trial && trial!=TR_DONE+1 &&
            ((down&(1<<12)) || (touch_row==M_RESUME && (t_x-t_minx)*640.0/(t_maxx-t_minx)>=387))) {
            pthread_mutex_lock(&mx);
            meter_arm(&meter);
            pthread_mutex_unlock(&mx);
            done=1; continue;
        }
        if (down & 1) {
            if (armed>=0) { armed=-1; redraw=1; continue; }
            if (!page) { done=1; continue; }
            if(card_section(page)>0) {
                quick=PAGE_VIDEO;sel=card_count(quick)-1;
                redraw=1;option_error=0;continue;
            }
            target=PAGE_PAUSE;
        } else if ((down & (1<<9)) && (!page || options)) {       // on a settings tab X resets, as in the library
            target=options?PAGE_PAUSE:
                   hires && profile?card_advanced_entry():card_fallback();
        } else if (hires && (down & (3<<10))) {
            int step=(down & (1<<11))?1:DISPLAY_TABS-1;
            target=(card_tab_id(page)+step)%DISPLAY_TABS;
            if (!profile) target=options?PAGE_PAUSE:card_fallback();
        } else if (display_has_pager(card_section(page)) && (down & (3<<12))) {
            target=card_next_advanced(page,(down&(1<<12))?-1:1);
        } else if (card_section(page)>0 && ((sel==0 && (down&16)) || (sel==count-1 && (down&32)))) {
            target=card_next_advanced(page,(down&16)?-1:1);
        }
        if (target>=0) {
            if (target>0 && target!=PAGE_GRAPHICS && !profile) continue;
            armed=-1; report=0;
            options=target==PAGE_GRAPHICS;
            quick=options?0:target;
            sel=card_section(target)>=0 && (down&16)?card_count(target)-1:0;
            redraw=1; option_error=pin_status=0;
            if (options || quick==PAGE_QUICK) gl_adjust(GFX_MODS,0);
            continue;
        }
        if (quick && profile && pv.changed && ((down & (1<<1)) || footer==1)) {
            // The Pause tab asks before the game restarts. B keeps playing.
            quick=0; sel=armed=M_RESTART; report=0;
            redraw=1; option_error=pin_status=0; continue;
        }
        if (hires && ((down & (1<<2)) || footer==1)) {
            if (!page && (sel==M_SAVE || sel==M_LOAD)) continue;
            details=(details+1)%3; redraw=1; continue;
        }
        const int alt=hires && profile && ((down & (page?1<<9:1<<1)) || footer==2);
        if (alt && !page) {
            armed=-1; report=0;
            pin_status=card_pin(card_profile,bg,FW,FH)?1:-1;
            redraw=1; continue;
        }
        if (down & 1<<4) { sel=pause_step(page,count,sel,-1); redraw=1; }
        if (down & 1<<5) { sel=pause_step(page,count,sel,1); redraw=1; }
        if (down & 1<<6) adj=-1;
        if (down & 1<<7) adj=1;
        if ((down & (1<<8)) && !(down & 0xF0)) act=1;
        if (touch_row>=0) {
            sel=touch_row; redraw=1;
            if (pv.stepper[sel]) {
                double x=(t_x-t_minx)*640.0/(t_maxx-t_minx);
                if (x>=390) adj=side;
                else if (!page && (sel==M_SAVE || sel==M_LOAD)) act=1;
            } else act=1;
        } else if (tapped && !hires) {
            double fx,fy;
            if (touch_frame(&fx,&fy)) {
                int i=rh?((int)fy-ry0)/rh:count;
                if (rh && fy>=ry0 && i<count) {
                    sel=i; redraw=1;
                    if (options?i<GFX_BACK:(i>=M_VOL && i<=M_FF)) adj=fx<bx+bw/2?-1:1;
                    else act=1;
                }
            }
        }
        if (redraw || act || adj) pin_status=option_error=0;
        if (quick) {
            int action=card_action(quick,sel);
            if(action==DISPLAY_MORE || action==DISPLAY_ADVICE) {
                if(act || adj>0) {
                    if(action==DISPLAY_MORE){quick=card_advanced_entry();sel=0;}
                    else {advice_open=1;play_card_cue(CARD_SELECT);}
                    redraw=1;
                }
                continue;
            }
            if(card_mapping_row(quick,sel)){
                if(act){mapping=1;map_open_game();redraw=1;}
                continue;
            }
            if (alt || adj || act) {
                int gfx=card_gfx_row(quick,sel),step=alt?0:adj?adj:1;
                if(gfx<0 && card_key(quick,sel)==CARD_API && card_asks_vulkan(step)) {
                    vulkan=(struct vulkan_prompt){1,step};
                    play_card_cue(CARD_SELECT);
                }
                else if(vert_status && card_key(quick,sel)==1) continue;
                else if(gfx<0) option_error=!card_adjust(card_key(quick,sel),step);
                else if(gfx==GFX_HALF || gfx==GFX_GPU) option_error=card_graphics_change(gfx,step);
                else if(!alt) option_error=gl_adjust(gfx,step);
                redraw=1;
            }
            continue;
        }
        if (options) {
            if (sel==GFX_BACK && act) { options=0; sel=0; redraw=1; }
            else if ((sel==GFX_HALF || sel==GFX_GPU) && profile && (alt || adj || act)) {
                option_error=card_graphics_change(sel,alt?0:adj?adj:1);
                redraw=1;
            }
            else if (sel<GFX_BACK && (adj || act)) {
                option_error=gl_adjust(sel,adj ? adj : 1);
                redraw=1;
            }
            continue;
        }
        if (previous_row != sel) { armed = -1; report = 0; }
        if (adj && (sel==M_SAVE || sel==M_LOAD)) {
            int count=SLOT_COUNT+(sel==M_LOAD && undo_info.bytes);
            int index=sel==M_LOAD && undo_selected ? SLOT_COUNT : state_slot;
            index=(index+count+(adj>0?1:-1))%count;
            undo_selected=index==SLOT_COUNT;
            if (!undo_selected) state_slot=index;
            armed=-1; report=0; redraw=1; continue;
        }
        if (!done && act && (sel == M_SAVE || sel == M_LOAD)) {
            int warning=sel==M_LOAD?room_load_warning():0;
            if (warning) {
                report=warning; armed=-1; redraw=1; continue;
            }
            if (sel==M_LOAD && !(undo_selected?undo_info.bytes:slots.item[state_slot].bytes)) {
                report=2; armed=-1; redraw=1; continue;
            }
            if (armed == sel) {
                if (sel==M_SAVE && bg) {
                    pm_thumb_make(saved_picture.pixels,SLOT_W,SLOT_H,bg,FW,FH,tx,ty,tw,th);
                    saved_picture.mode=meter.scale_mode;
                    have_picture=1;
                }
                if (sel==M_SAVE) undo_selected=0;
                state_action = sel;
                done = 1;
            } else {
                armed = sel;
                report = 0;
                redraw = 1;
            }
        }
        if (hires && sel==M_BRIGHT && (act || adj)) {
            tools=(struct tool_view){.page=1};
            redraw=1; continue;
        }
        if (hires && sel==M_ACH && (act || adj)) {
            tools=(struct tool_view){0};
            ach_menu_open(&tools);
            redraw=1; continue;
        }
        if (act && sel == M_RESUME) done = 1;
        if (!done && act && sel==M_RESTART) {
            if (armed==M_RESTART) {
                restart_game=1; quit_req=1; done=1;
            } else { armed=M_RESTART; report=0; redraw=1; }
            continue;
        }
        if (act && sel == M_QUIT) { manual_quit = 1; quit_req = 1; done = 1; }
        if (act && (sel == M_VOL || sel == M_BRIGHT || sel == M_FIT || sel == M_FPS || sel == M_FF)) adj = 1;
        if (adj && sel == M_VOL) { vol = volume(adj); redraw = 1; }
        if (adj && sel == M_BRIGHT) { bri = bright(adj); redraw = 1; }
        if (vert_status && adj && sel==M_FIT) continue;
        if (hires && profile && adj && (sel==M_FIT || sel==M_FPS)) {
            option_error=!card_adjust(sel==M_FIT?1:4,adj);
            redraw=1;
            continue;
        }
        if (adj && sel == M_FIT) { screen_fit_set((fit_pick + (adj > 0 ? 1 : FIT_N - 1)) % FIT_N); redraw = 1; }
        if (adj && sel == M_FPS) { overlay_toggle(); redraw = 1; }
        if (adj && sel == M_FF) { ff_on = !ff_on; redraw = 1; }
    }
    room_close();
    card_close();
    touch_hold();
    menu_scene.frame=NULL; menu_scene.plain=NULL;
    free(bg); free(thumb); free(back); free(backdrop);
    if (hires && profile && pcm) snd_pcm_drop(pcm);
    if (!quit_req) {
        layout_apply(src);
        // Only the high-res menu owns a different top FB during pause.
        platform_resume(src, hires, shown_once);
        commit_game(src); audio_pause(0);
    }
    if (hires) pm_fonts_close();
    pthread_mutex_lock(&mx); scr[0].have_seq = scr[1].have_seq = 0; pthread_mutex_unlock(&mx);   // 멈춰 있던 동안은 놓친 주사로 세지 않는다
    resume_mask = pad_raw();
    m_free();
    say("메뉴 닫힘");
}
#include "keyboard-ui.h"
static long rss_kb(void) {
    long v = 0; char l[128]; FILE *f = fopen("/proc/self/status", "r");
    while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "VmRSS:", 6)) v = atol(l + 6);
    if (f) fclose(f);
    return v;
}
static volatile sig_atomic_t ctl_shot;
static void ctl_poll(void) {
    static char buf[256]; static int n;
    ssize_t r = read(ctl_fd, buf + n, sizeof buf - 1 - n);
    if (r <= 0) return;
    n += r; buf[n] = 0;
    for (char *nl; (nl = strchr(buf, '\n')); ) {
        *nl = 0; char nm[16]; int h = 0;
        if (sscanf(buf, "K %15s %d", nm, &h) == 2) {
            int w = 0; for (int i = 0; i < n_akeys; i++) if (akeys[i].to > frame_no) akeys[w++] = akeys[i];   // 지난 것은 비운다
            n_akeys = w;
            if (auto_add((int)frame_no, nm, h)) say("ctl %ld:%s:%d", frame_no, nm, h);
        } else if (!strcmp(buf, "SHOT")) { shot_req = 1; ctl_shot = 1; }
        else if (!strcmp(buf, "REC")) rec_req = 1;
        else if (!strcmp(buf, "CAM")) dev_req = 1;
        else if (!strcmp(buf, "AMIIBO")) dev_req = 2;
        else if (sscanf(buf, "FF %d", &h) == 1) { ff_on = h; say("ctl %ld FF %d", frame_no, h); }
        else if (!strcmp(buf, "QUIT")) quit_req = 1;
        else if (sscanf(buf, "FIT %d", &h) == 1) { screen_fit_set(h); say("ctl %ld FIT %d", frame_no, h); }
        else if (sscanf(buf, "AA %d", &h) == 1) { auto_a_from = h > 0 ? (int)frame_no : -1; auto_a_per = h; say("ctl %ld AA %d", frame_no, h); }
        n -= (int)(nl + 1 - buf); memmove(buf, nl + 1, n + 1);
    }
    if (n >= (int)sizeof buf - 1) n = 0;
}
// BananaOS resumes the stopped process group just before terminating it
// on sleep poweroff. Normal wake also sends SIGCONT. Never save in a handler.
static volatile sig_atomic_t continued_at, term_received;
static sig_atomic_t signal_time(void) {
    int saved=errno;
    struct timespec ts;
    sig_atomic_t t=clock_gettime(CLOCK_MONOTONIC,&ts)==0 ? (sig_atomic_t)ts.tv_sec : 0;
    errno=saved;
    return t;
}
static void on_sig(int s) {
    if (s==SIGCONT) {
        continued_at=signal_time();
    } else if (s==SIGUSR2) shot_req=1;
    else {
        if (s==SIGTERM && !term_received) term_received=signal_time();
        quit_req=1;
    }
}
static int sleep_poweroff(const char *path) {
    // A frame may still be waiting on storage when both signals arrive.
    const sig_atomic_t resumed=continued_at, stopped=term_received;
    if (resumed<=0 || stopped<resumed || stopped-resumed>2) return 0;
    // /run/banana/away is maintained by bananad. On an ordinary wake
    // the second field returns to zero. Fail closed on older OS builds.
    FILE *in=fopen(path,"r");
    if (!in) return 0;
    double total,since;
    char extra;
    int ok=fscanf(in,"%lf %lf %c",&total,&since,&extra)==2 &&
           total>=0 && since>0 && since<=(double)resumed+1;
    fclose(in);
    return ok;
}
// 표준 입력 명령 (BananaFront / RetroArch 와 같은 낱말). /dev/null 이면 첫 읽기에서 끝(EOF)이 와서 그만 본다
static int stdin_on = 1;
#ifdef PEEL_BACKGROUND_SAVE
// The app was left. A moment later its state is kept, in case the system ends it.
static struct { int wanted,tries; double next; } background;
#endif
static void stdin_poll(void) {
    static char buf[128]; static int n;
    ssize_t r = read(0, buf + n, sizeof buf - 1 - n);
    if (r == 0 || (r < 0 && errno != EAGAIN)) { stdin_on = 0; return; }
    if (r < 0) return;
    n += r; buf[n] = 0;
    for (char *nl; (nl = strchr(buf, '\n')); ) {
        *nl = 0; char *c = buf; while (*c == ' ') c++;
        size_t l = strlen(c); while (l && (c[l - 1] == '\r' || c[l - 1] == ' ')) c[--l] = 0;
        if (!strcmp(c, "QUIT")) quit_req = 1;
        else if (!strcmp(c, "MENU_TOGGLE")) menu_req = 1;
        else if (!strcmp(c, "MENU_OPEN")) { if (!pause_active) menu_later = 1; }   // the app went to the background
#ifdef PEEL_BACKGROUND_SAVE
        else if (!strcmp(c, "CHECKPOINT")) { background.wanted=1; background.tries=0; background.next=now()+0.5; }
        else if (!strcmp(c, "VISIBLE")) background.wanted=0;
#endif
#ifdef PEEL_CAMERA_FILE
        else if (!strcmp(c, "CAMERA")) dev_req = 3;   // a new picture, for after the menu
#endif
        else if (!strcmp(c, "FAST_FORWARD")) ff_on = !ff_on;
        else if (!strcmp(c, "SCREENSHOT")) shot_req = 1;
        else if (!strcmp(c, "RECORD_TOGGLE")) rec_req = 1;
        else if (!strcmp(c, "FPS_TOGGLE")) overlay_toggle();
        else if (!strcmp(c, "SCREEN_FIT_TOGGLE")) screen_fit_next();
        else if (!strncmp(c, "SAVE_STATE", 10) || !strncmp(c, "LOAD_STATE", 10)) { printf("%s UNSUPPORTED\n", c); fflush(stdout); }
        else if (*c) say("모르는 명령: %s", c);
        n -= (int)(nl + 1 - buf); memmove(buf, nl + 1, n + 1);
    }
    if (n >= (int)sizeof buf - 1) n = 0;
}

// 시험용 (PEEL_PIN): 일이 많은 두 스레드(에뮬레이션 = 주 스레드, 코어의 GpuDecoder)를 코어 하나씩에 묶는다. 2 = 우선순위도 올린다
static void pin_threads(int mode) {
    DIR *d = opendir("/proc/self/task"); struct dirent *e; int me = (int)syscall(SYS_gettid);
    while (d && (e = readdir(d))) {
        int tid = atoi(e->d_name); if (tid <= 0) continue;
        char p[64], nm[32] = ""; snprintf(p, sizeof p, "/proc/self/task/%d/comm", tid);
        FILE *f = fopen(p, "r"); if (f) { if (!fgets(nm, sizeof nm, f)) nm[0] = 0; fclose(f); }
        int cpu = tid == me ? 3 : !strncmp(nm, "GpuDecoder", 10) ? 2 : -1;
        cpu_set_t cs; CPU_ZERO(&cs);
        if (cpu >= 0) CPU_SET(cpu, &cs); else { CPU_SET(0, &cs); CPU_SET(1, &cs); }
        int r = sched_setaffinity(tid, sizeof cs, &cs);
        if (cpu >= 0 && mode >= 2) setpriority(PRIO_PROCESS, tid, -10);
        if (cpu >= 0) say("스레드 %d (%.*s) -> CPU %d%s", tid, (int)strcspn(nm, "\n"), nm, cpu, r ? " 실패" : "");
    }
    if (d) closedir(d);
}
#define SYM(T, n) __typeof__(T) n##_p = (T)dlsym(core, #n); if (!n##_p) die("코어에 %s 없음", #n)
#define NH 2000
static int hud_cooling(void) {
    for(int i=0;i<16;i++) {
        char path[128],type[64];
        snprintf(path,sizeof path,"/sys/class/thermal/cooling_device%d/type",i);
        FILE *f=fopen(path,"r");
        if(!f)continue;
        int ok=fscanf(f,"%63s",type)==1;
        fclose(f);
        if(!ok || (!strstr(type,"cpufreq") && !strstr(type,"devfreq")))continue;
        snprintf(path,sizeof path,"/sys/class/thermal/cooling_device%d/cur_state",i);
        f=fopen(path,"r");
        if(!f)continue;
        int state=0;
        ok=fscanf(f,"%d",&state)==1;
        fclose(f);
        if(ok && state>0)return 1;
    }
    return 0;
}
#include "rescue.h"
#include "save-status.h"
#ifdef PEEL_STORM_HEADER
#include PEEL_STORM_HEADER
#endif

// Local development trace. Read /proc at lifecycle boundaries and existing
// periodic log checkpoints only. Zero denotes an unavailable measurement.
static void memory_sample(const char *phase) {
    if(!diagnostic_enabled || strcmp(envs("PEEL_MEMORY_TRACE","0"),"1"))return;
    struct rusage usage={0};
    getrusage(RUSAGE_SELF,&usage);
    say("Memory phase=%s renderer=%s rss_kib=%ld peak_kib=%ld available_kib=%ld",
        phase,vk_direct?"vulkan":"opengl",rss_kb(),usage.ru_maxrss,rescue_available());
}

static const char *rescue_text(int rc) {
    int lang=notice_language();
#ifdef PEEL_BACKGROUND_SAVE
    return rc?pm_pick(lang,"Auto-save failed","자동 저장 실패","自动保存失败","自動儲存失敗"):
              pm_pick(lang,"Auto-save complete","자동 저장 완료","自动保存完成","自動儲存完成");
#endif
    return rc?pm_pick(lang,"Emergency save failed","긴급 저장 실패","紧急保存失败","緊急儲存失敗"):
              pm_pick(lang,"Emergency state saved","긴급 저장 완료","紧急保存完成","緊急儲存完成");
}

// The checkpoint of this game and scale mode, whatever asked for it.
static struct rescue_watch pressure;
static struct slot_info checkpoint;
static int rescue_written, rescue_loaded, rescue_pending;
static double rescue_began;
static int rescue_start(slot_io io,state_begin begin) {
    mkdir(PEEL_DATA_ROOT "/states",0755);
    mkdir(PEEL_SLOT_ROOT,0755);
    refresh_slots();
    save_status_begin(0);
    int rc=slots_ready && slot_rescue_info(&checkpoint,&slots,meter.scale_mode)
         ? rescue_write(io,begin,&checkpoint) : 6;
    rescue_pending=!rc && begin;
    return rc;
}
#ifdef PEEL_BACKGROUND_SAVE
#include "background-save.h"
#endif

// Report launch values after the restore overrides and renderer fallback.
// Only known options are queried. Do not dump the environment or profile.
static const char *graphics_option(const char *key,const char *fallback) {
    for(int i=0;i<n_opts;i++)if(!strcmp(opts[i].k,key))return opts[i].v;
    return fallback;
}
static void graphics_report(void) {
    say("Presentation scaling=%s low_latency=%s",nearest_panel?"nearest":"default",
        !strcmp(envs("PEEL_LOW_LATENCY","0"),"1")?"on":"off");
    say("Graphics v1 renderer=%s internal=%s bottom=%s auto=%u top_min=%s bottom_min=%s fit=%s vert=%s fps=%d",
        vk_direct?"vulkan":"opengl",graphics_option("citra_resolution_factor","1"),
        envs("PEEL_BOTTOM_SCALE","0"),meter.scale_mode,envs("PEEL_TOP_MIN","1"),
        envs("PEEL_BOTTOM_MIN","0.75"),fit_name[fit_pick],envs("PEEL_VERT_PLUS","off"),fps_on);
    say("Graphics v1 filter=%s strength=%s screen=%s color=%s output=%s upscaling=%s sampling=%s accurate=%s model=%s clock=%s slider=%s timing=%s",
        envs("PEEL_SCREEN_FILTER","off"),envs("PEEL_FILTER_STRENGTH","50"),
        envs("PEEL_FILTER_SCREEN","both"),envs("PEEL_COLOR_CORRECTION","off"),
        graphics_option("citra_output_resolution_factor","default"),
        graphics_option("citra_screen_upscaling","off"),graphics_option("citra_texture_sampling","GameControlled"),
        graphics_option("citra_shaders_accurate_mul","disabled"),
        !strcmp(graphics_option("citra_is_new_3ds","New 3DS"),"Old 3DS")?"old":"new",
        graphics_option("citra_cpu_clock_percentage","100"),graphics_option("citra_factor_3d","0"),
        graphics_option("citra_simulate_3ds_gpu_timings","disabled"));
    if(!vk_direct)
        say("Graphics v1 skip=%s pace=%s compile=%s cache=%s geometry=%s half=%s reuse=%s dedup=%s depth=%s ahead=%s",
            envs("PEEL_GL_FRAMESKIP","0"),envs("PEEL_GL_RENDER_PACE","off"),
            envs("AZAHAR_GL_ASYNC_SHADERS","2"),envs("MESA_SHADER_CACHE_MAX_SIZE","default"),
            envs("PEEL_GL_GPU_GS","1"),envs("AZAHAR_GL_HALF_SCALE_TARGETS","0"),
            envs("PEEL_GL_BOTTOM_REUSE","1"),envs("PEEL_GL_REACHABLE_VS","1"),envs("PEEL_GL_VERTEX_W","1"),
            envs("PEEL_GL_SHADER_AHEAD","1"));
}

// No next frame after presenter_stop. Reserve over 11 MiB above run-peel's
// 60000 KiB guard for the streaming save. File cache and
// unrelated allocations can still move MemAvailable during shutdown.
enum { SLEEP_SAVE_MIN = 70 * 1024 };

struct sleep_save_status {
    int enabled, restarting, restoring, preserve, plugin, retry, ready, keyboard;
};

static const char *sleep_save_skip(long kb,struct sleep_save_status s) {
    if (!s.enabled) return "disabled";
    if (s.restarting) return "restart";
    if (s.restoring) return "restore-pending";
    if (s.preserve) return "preserve-previous";
    if (s.plugin) return "plugin";
    if (s.retry) return "retry";
    if (!s.ready) return "not-ready";
    if (s.keyboard) return "keyboard";
    if (kb<=0) return "memory-unknown";
    if (kb<SLEEP_SAVE_MIN) return "low-memory";
    return NULL;
}

static int quick_error(int rc,const char *reason) {
    say("Quick save failed reason=%s result=%d available_kib=%ld",reason,rc,rescue_available());
    return rc;
}

// The slot directory records the scale mode even without a thumbnail.
// Avoid a full framebuffer allocation and GPU readback under pressure.
static int quick_preview(long available_kib) {
    if(available_kib>0 && available_kib<RESCUE_MIN)return 0;
    unsigned char *bg=malloc((size_t)FW*FH*4);
    if(!bg)return 0;
    int x,y,w,h;
    screen_rect(0,&x,&y,&w,&h);
    read_frame(b_front,bg);
    pm_thumb_make(saved_picture.pixels,SLOT_W,SLOT_H,bg,FW,FH,x,y,w,h);
    saved_picture.mode=meter.scale_mode;
    free(bg);
    return 1;
}

static int quick_save(slot_io peel_state_v1_p,long available_kib) {
    if(!peel_state_v1_p)return quick_error(6,"missing-state-api");
    if(b_front<0 || (!vk_direct && !glReadPixels))return quick_error(6,"no-frame");
    refresh_slots();
    struct slot_info target;
    if(!slots_ready || !slot_quick_info(&target,&slots,meter.scale_mode))return quick_error(6,"slot");
    int preview=quick_preview(available_kib);
    mkdir(PEEL_DATA_ROOT "/states",0755);
    mkdir(PEEL_SLOT_ROOT,0755);
    int rc=peel_state_v1_p(target.dir,game_path,0);
    if(rc)return quick_error(rc,rc==SLOT_BUSY?"core-busy":rc==4?"write":rc==6?"unsupported":"core");
    // Touch the previous preview only after the atomic state write succeeded.
    if(!preview || !slot_picture_write(&target,&saved_picture)) {
        char path[320];snprintf(path,sizeof path,"%s.thumb",target.path);unlink(path);
        say("Quick save committed without preview reason=%s",preview?"thumbnail-write":"memory");
    }
    return 0;
}

// Hint code and read-only constants of the selected AArch64 core. A single
// load segment also includes large symbol and relocation tables. Missing
// section headers just leave normal demand paging in effect.
enum { CORE_HINT_BYTES=25*1024*1024, CORE_HINT_RESERVE_KIB=192*1024 };
static void *prefetch_core(void *path) {
    const double until=now()+1.5;
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if(fd<0) return NULL;
    struct stat st;
    Elf64_Ehdr h;
    Elf64_Shdr sections[64];
    size_t budget=CORE_HINT_BYTES;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<(off_t)sizeof h ||
       pread(fd,&h,sizeof h,0)!=sizeof h || memcmp(h.e_ident,ELFMAG,SELFMAG) ||
       h.e_ident[EI_CLASS]!=ELFCLASS64 || h.e_machine!=EM_AARCH64 ||
       h.e_shentsize!=sizeof sections[0] || !h.e_shnum || h.e_shnum>64) goto done;
    const size_t bytes=h.e_shnum*sizeof sections[0];
    if(h.e_shoff>(uint64_t)st.st_size || bytes>(uint64_t)st.st_size-h.e_shoff ||
       pread(fd,sections,bytes,h.e_shoff)!=(ssize_t)bytes) goto done;
    for(unsigned i=0;i<h.e_shnum && budget;i++) {
        const Elf64_Shdr *s=&sections[i];
        if(s->sh_type!=SHT_PROGBITS || !(s->sh_flags&SHF_ALLOC) || (s->sh_flags&SHF_WRITE) ||
           s->sh_offset>(uint64_t)st.st_size || s->sh_size>(uint64_t)st.st_size-s->sh_offset) continue;
        for(size_t at=0;at<s->sh_size && budget;) {
            size_t n=s->sh_size-at;
            if(n>256*1024) n=256*1024;
            if(n>budget) n=budget;
            if(now()>=until || posix_fadvise(fd,s->sh_offset+at,n,POSIX_FADV_WILLNEED)) goto done;
            budget-=n;
            at+=n;
        }
    }
done:
    close(fd);
    return NULL;
}

int main(int argc, char **argv) {
    t_start = now();
    const char *lp = getenv("PEEL_LOG");
    logf_ = lp ? log_open(lp) : NULL; if (!logf_) logf_ = stderr;
    setvbuf(logf_, NULL, _IOLBF, 0);
    if (argc < 3) { fprintf(stderr, "usage: peel core.so game\n"); return 1; }
    snprintf(savedir, sizeof savedir, "%s", envs("PEEL_SAVE", PEEL_LEGACY_ROOT "/peel/save"));
    snprintf(sysdir, sizeof sysdir, "%s", envs("PEEL_SYSTEM", PEEL_LEGACY_ROOT "/system"));
    mkdir(savedir, 0777); mkdir(sysdir, 0777);
    have_auto = getenv("PEEL_KEYS") || getenv("PEEL_AUTO_A") || getenv("PEEL_CTL"); auto_init();
    int nodrop = getenv("PEEL_NODROP") != NULL;
    // Development benchmark only. Both paths still use synchronized KMS flips.
    int clock_pacing=!strcmp(envs("PEEL_TEST_PACING",""),"clock");
    int full_wait=!strcmp(envs("PEEL_PRESENT_WAIT",""),"full");
    if(clock_pacing) {
        meter.invalid=1;
        say("Timing experiment: clock pacing, synchronized display");
    }
    long max_frames = atol(envs("PEEL_FRAMES", "0"));                 // 시험용: 이 프레임 수에서 스스로 끝낸다
    const char *shot_at = getenv("PEEL_SHOT_AT");                     // 시험용: "4800,8400,..." 프레임에서 화면 저장
    int dbg_in = getenv("PEEL_DEBUG_INPUT") != NULL; uint16_t dbg_pad = 0; int dbg_touch = 0;
    struct sigaction sa = {0}; sa.sa_handler = on_sig;
    sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL); sigaction(SIGUSR1, &sa, NULL); sigaction(SIGUSR2, &sa, NULL);
    sa.sa_flags=SA_RESTART;
    sigaction(SIGCONT,&sa,NULL);
    signal(SIGPIPE, SIG_IGN);
    pthread_t prefetch;
    if(rescue_available()>CORE_HINT_RESERVE_KIB+CORE_HINT_BYTES/1024 &&
       pthread_create(&prefetch,NULL,prefetch_core,argv[1])==0)
        pthread_detach(prefetch);
    card_profile=getenv("PEEL_GAME_SETTINGS");
    map_read_profile(card_profile,&map_controls.config);
    game_path = argv[2]; log_min = atoi(envs("PEEL_LOGLEVEL", "2"));
    fcntl(0, F_SETFL, fcntl(0, F_GETFL) | O_NONBLOCK);
    long probe_at = atol(envs("PEEL_STATE_PROBE", "0"));              // 시험용: 이 프레임에서 상태 저장 크기를 재 본다
    say("Peel v1: core=%s game=%s save=%s", argv[1], argv[2], savedir);
    opts_load(envs("PEEL_OPTS", PEEL_LEGACY_ROOT "/core-options.cfg"));
    // The launcher shares the per-game dead zone with tilt and pointer input.
    int deadzone=atoi(envs("PEEL_TILT_DEADZONE","15"));
    map_controls.deadzone_pct=deadzone>=0 && deadzone<=35 ? deadzone : 15;
    tilt_init(false,map_controls.deadzone_pct);
    tilt_choose(atoi(envs("PEEL_R2_TILT","0")),0);
    board_type=stick_board();
    right_off=!strcmp(envs("PEEL_RIGHT_STICK_OFF","0"),"1");
    vk_direct = !strcmp(envs("PEEL_VK_DIRECT", "0"), "1");
    nearest_panel = !strcmp(envs("PEEL_NEAREST","0"),"1");
#ifdef PEEL_IDLE_HEADER
    dim.seconds=atoi(envs("PEEL_IDLE_DIM","0"));
#endif
    drm_open();
#ifdef PEEL_STORM_HEADER
    storm_recall();
#endif
    if (!vk_direct) egl_open();
    input_open();
    map_controls.right_disabled=disable_right_binding();
    if(map_controls.right_disabled)say("Physical right stick disabled (%s)",right_off?"setting":"single-stick board");

    gl_options_load(savedir);
    say("Graphics half-scale targets=%s",getenv("AZAHAR_GL_HALF_SCALE_TARGETS")?getenv("AZAHAR_GL_HALF_SCALE_TARGETS"):"unset");
    if (picks[4]) {
        char path[384];
        snprintf(path,sizeof path,"%s/peel-gles.log",savedir);
        int fd=open(path,O_RDWR|O_CREAT|O_TRUNC|O_NOFOLLOW,0644);
        if (fd>=0) { if (dup2(fd,STDERR_FILENO)>=0) metrics_fd=STDERR_FILENO; if (fd!=STDERR_FILENO) close(fd); }
    }
    diagnostic_enabled=!strcmp(envs("PEEL_RUN_DIAGNOSTICS","0"),"1");
    refresh_stick_role();
    int resume_slot=atoi(envs("PEEL_RESUME_SLOT","0"));
    if (resume_slot<1 || resume_slot>SLOT_COUNT) resume_slot=0;
    int quick_restore=!resume_slot && !strcmp(envs("PEEL_QUICK_LOAD","0"),"1");
    int rescue_restore=!resume_slot && !strcmp(envs("PEEL_QUICK_LOAD",""),"rescue");
    const int automatic=quick_restore && !strcmp(envs("PEEL_AUTO_RESUME",""),"load");
    const int restore_error=automatic?EXIT_AUTO_FAILED:74;
    int resume_fallback=!strcmp(envs("PEEL_AUTO_RESUME",""),"fallback");
    if(quick_restore || rescue_restore)resume_slot=1;
    // The renderer caches its mode at startup. Apply the picker's selection
    // before dlopen and keep the stored profile for the next normal launch.
    if(!resume_slot)unsetenv("PEEL_RESTORE_MODE");
    const int restore_mode=card_restore_mode();
    struct run_window window={0};
    const char *top_min,*bottom_min;
    meter.scale_mode=card_scale_profile(card_profile,&top_min,&bottom_min);
    if (!vk_direct) {
        setenv("PEEL_BOTTOM_MIN",bottom_min,1);
        if (meter.scale_mode) say("Auto scale bottom minimum=%s",bottom_min);
    }
    setenv("PEEL_TOP_MIN",top_min,1);
    if (meter.scale_mode==2) say("Auto scale top minimum=%s",top_min);
    unsetenv("PEEL_RESTORE_MODE");
    if(restore_mode>=0) {
        if((int)meter.scale_mode!=restore_mode)leave(restore_error);
        say("Restore session auto scale mode=%d",restore_mode);
    }
    setenv("PEEL_DYNAMIC_SCALE",meter.scale_mode==2?"2":meter.scale_mode==1?"1":"0",1);
    rooms_startup();
    // Each renderer handles fixed and automatic scaling in the same library.
    memory_sample("before-core");
    void *core = dlopen(argv[1], RTLD_NOW);
    if (core && meter.scale_mode) scale_status=dlsym(core,"peel_dynamic_status");
    if (core && meter.scale_mode && !scale_status) {
        if(restore_mode>0) {say("Saved auto scale unavailable");leave(restore_error);}
        // Use fixed save slots with a legacy fixed-only core.
        meter.scale_mode=0;
        setenv("PEEL_DYNAMIC_SCALE","0",1);
        say("Auto scale unavailable, using fixed scale");
    }
    if (!core) die("dlopen core: %s", dlerror());
    const char *vert = envs("PEEL_VERT_PLUS","off");
    if (!strcmp(vert,"auto") || !strcmp(vert,"on"))
        vert_status = dlsym(core,"peel_vert_status");
    rooms_bind(core);
    mod_select=dlsym(core,"peel_mod_select");
    devices_bind(core);
    SYM(void (*)(retro_environment_t), retro_set_environment); SYM(void (*)(retro_video_refresh_t), retro_set_video_refresh);
    SYM(void (*)(retro_audio_sample_t), retro_set_audio_sample); SYM(void (*)(retro_audio_sample_batch_t), retro_set_audio_sample_batch);
    SYM(void (*)(retro_input_poll_t), retro_set_input_poll); SYM(void (*)(retro_input_state_t), retro_set_input_state);
    SYM(int (*)(const char*, const char*, int), peel_state_v1);
    int (*state_begin_p)(const char*,const char*)=dlsym(core,"peel_state_begin_v1");
    int (*state_finish_p)(int)=dlsym(core,"peel_state_finish_v1");
    if (!state_finish_p) state_begin_p=NULL;
    SYM(void (*)(void), retro_init); SYM(void (*)(struct retro_system_av_info *), retro_get_system_av_info);
    SYM(bool (*)(const struct retro_game_info *), retro_load_game); SYM(void (*)(void), retro_run);
    SYM(void (*)(void), retro_unload_game); SYM(void (*)(void), retro_deinit); SYM(size_t (*)(void), retro_serialize_size);
    retro_set_environment_p(env_cb); retro_init_p();
    memory_sample("initialized");
    if(diagnostic_enabled)diagnostic_modules();
    if (!keyboard_install(core)) say("SWKBD: incompatible core, keeping default applet");
    retro_set_video_refresh_p(video_cb); retro_set_audio_sample_p(audio_one); retro_set_audio_sample_batch_p(audio_batch);
    retro_set_input_poll_p(game_input_poll); retro_set_input_state_p(input_state);
    struct retro_game_info gi = {.path = argv[2]};
    if (!retro_load_game_p(&gi)) die("retro_load_game 실패");
    memory_sample("loaded");
    video_playing=dlsym(core,"peel_video_playing_v1");
    plugin_status=dlsym(core,"peel_plugin_status_v1");
    ach_init(core);
    unsigned plugin_rc=0;
    int plugin_report=0;
    const int selected_plugin=!!*envs("PEEL_3GX","");
    struct retro_system_av_info av = {0}; retro_get_system_av_info_p(&av); ff_core_fps = av.timing.fps;
    say("geometry %ux%u max %ux%u fps %.3f audio %.0f Hz", av.geometry.base_width, av.geometry.base_height, av.geometry.max_width, av.geometry.max_height, av.timing.fps, av.timing.sample_rate);
    new_geom_w = new_geom_h = 0;
    { const char *tp = getenv("PEEL_TRACE"); if (tp && (trf = fopen(tp, "w"))) setvbuf(trf, NULL, _IOFBF, 1 << 16); }
    trace_images = trf ? atoi(envs("PEEL_CONTENT_TRACE", "0")) : 0;
    want_top_fg = !strcmp(envs("PEEL_TOP_FRAMEGEN", "0"), "1");
    overlay_set(!strcmp(envs("PEEL_FPS","0"),"3")?3:!strcmp(envs("PEEL_FPS","0"),"2")?2:!strcmp(envs("PEEL_FPS","0"),"1"));
    ff_limit=ff_choice(getenv("PEEL_FF_LIMIT"));
    for (int i = 1; i < FIT_N; i++) if (!strcmp(envs("PEEL_SCREEN_FIT", "aspect"), fit_name[i])) fit_mode = fit_pick = i;
    if (fit_mode) say("screen fit: %s", fit_name[fit_mode]);
    if(diagnostic_enabled)graphics_report();
    bufs_make(av.geometry.base_width, av.geometry.base_height);
    if (present(0)) die("화면을 못 켬 (플레인 확대/뒤집기가 안 되는 기기?): %s", strerror(errno));
    audio_open(av.timing.sample_rate);
    if (have_hw) hw.context_reset();
    // The core has loaded the title and made its NAND files. No guest code runs before the first
    // retro_run. A restored state has read the list already, so leave the file as that state knew it.
    if (!resume_slot && strcmp(envs("PEEL_MII_REGISTER","1"),"0")) {
        const char *note=NULL;
        mii_register(savedir,&note);
        if (note) say("Mii list: %s",note);
    }
    cur = 1;
    // Minutes, set by run-peel from settings.conf. PEEL_SCREEN_OFF=0 never.
    idle.limit=atof(envs("PEEL_SCREEN_OFF","0"))*60;
    screen_idle_recover(&idle);
    struct volume_watch volume_osd={0};
    if(strcmp(envs("PEEL_VOLUME_INDICATOR","1"),"0")) {
        volume_osd.path="/run/banana/osd";
        volume_change(&volume_osd,1);
    }
    struct panel_sampler sampler={0};
    sampler.read_core=dlsym(core,"peel_metrics_v1");
    sampler.read_render=dlsym(core,"peel_render_metrics_v1");
    int panel_metrics=strcmp(envs("PEEL_PANEL_METRICS","1"),"0")!=0;
    meter.hz=av.timing.fps;
    trial_available=lab_begin(card_profile,getenv("PEEL_LAB_CONTEXT"));
    if (trial_available || getenv("PEEL_LAB_CONTEXT")) {
        const char* keys[]={"citra_resolution_factor",NULL,"citra_screen_upscaling",
                            "citra_screen_upscaling_sharpness","citra_texture_sampling"};
        for (int k=0;k<5;++k) {
            const char* value=k==1?fit_name[fit_pick]:NULL;
            for (int i=0;keys[k] && i<n_opts;++i)
                if (!strcmp(opts[i].k,keys[k])) { value=opts[i].v; break; }
            if (!lab_matches(k,value)) meter.invalid=1;
        }
        const char *frameskip=envs("PEEL_GL_FRAMESKIP","0");
        if (!lab_matches(6,!strcmp(frameskip,"1")?"on":"off"))meter.invalid=1;
        if (!lab_matches(5,!strcmp(envs("AZAHAR_GL_HALF_SCALE_TARGETS","0"),"1")?"on":"off")) meter.invalid=1;
    }
#ifdef PEEL_STORM_HEADER
    struct storm_watch storm={0};
    const long long storm_limit=atoll(envs("PEEL_STORM_RATE","20000")); // 0 turns the check off
#endif
    double after_save=0;
    long save_frame=0, save_under=0, save_drop=0, save_stretch=0;
    char save_reason[128]="";
    int save_report=0; // 1 = why the last automatic save failed, 2 = the newest one left
    const int rescue_enabled=peel_state_v1_p && !*envs("PEEL_RETRY","");
#ifdef PEEL_BACKGROUND_SAVE
    if(rescue_enabled)background_core=(struct background_core){peel_state_v1_p,state_begin_p,state_finish_p};
#endif
    int resume_retries=0, preserve_quick=0; long resume_at=0, preserve_from=0;
    if (resume_slot) {
        state_slot=resume_slot-1;
        refresh_slots();
    }
    int first_fps=fps_on;
    struct ff_clock speed_clock={0};
    double ff_start=0;
    long ff_first=0, ff_dupes=0, ff_audio=0;
    double ff_log=0, ff_peak_ms=0, checkpoint_at=now()+30;
    if (want_top_fg || probe_at) meter.invalid=1;
    presenter_start();
    say("준비 끝 %.2f s", now() - t_start);

    // 주 루프
    static unsigned hist[NH + 1];            // retro_run 시간 분포 (0.05 ms 칸)
    const char *sp = getenv("PEEL_STATS"); FILE *stf = sp ? fopen(sp, "w") : NULL;
    int seg = atoi(envs("PEEL_SEG", "600"));
    int pin = atoi(envs("PEEL_PIN", "0")), pinned = 0;
    // 속도 맞춤: 보통은 내놓은 그림이 화면에 올라갈 때(= 앞 플립이 끝날 때)까지 기다렸다가 다음 프레임을 돌린다 = 주사율에 맞음.
    // debt = 60Hz 일정보다 밀린 시간. 반 프레임 넘게 밀렸으면 기다리지 않고 바로 다음 프레임을 돌린다 (그림은 화면 스레드가 되는 대로 올림).
    double prev_run = period;
    long repeat_at = -1;
#ifdef PEEL_PRESENTER_CADENCE
    const int presenter_cadence = vk_direct && !strcmp(envs(PEEL_PRESENTER_CADENCE,"1"),"1");
#else
    const int presenter_cadence = 0;
#endif
    double t_prev = now(), debt = 0, seg_t0 = t_prev, seg_cpu0 = tcpu(), seg_run = 0, seg_max = 0, first_frame = 0;
    long seg_over = 0, resync = 0, seg_shown0 = 0, seg_drop0 = 0, seg_dupe0 = 0, seg_miss0 = 0, seg_flip0 = 0;
    long seg_over33 = 0, tot_over33 = 0, seg_hitch0 = 0, seg_str0 = 0;
    struct fps_meter fps={0};
    double seg_commit0 = 0;
    while (!quit_req) {
        if (stdin_on) stdin_poll();
        if (ctl_fd >= 0) ctl_poll();
        if (n_ffkeys) ff_on = auto_on(21, NULL, NULL);
        if (keyboard_pending()) {
            menu_req=state_shortcut=0;
            pause_active=1;
            if(tilt.enabled)tilt_center();
            framegen_reset(top_fg);
            card_pause(&playtime,now());
            after_save=0;
            audio_pause(1);
            keyboard_run();
            pause_active=0;
            if(quit_req)break;
            audio_pause(0);
            if(first_frame)card_start(&playtime,now());
            speed_clock.deadline=0;
            sampler.trial=0;
            sampler.metrics.version=sampler.render.version=0;
            sampler.next=0;
            window.start=0;
            t_prev=now();debt=0;fps.frame=0;
            seg_t0=t_prev;seg_cpu0=tcpu();seg_run=seg_max=0;seg_over=0;
        }
        // Wait for a real frame: r24u needs an initialized renderer to restore.
        if (menu_later && first_frame && !resume_slot) { menu_later=0; menu_req=1; }   // a restore comes first
        int restoring=resume_slot && first_frame && frame_no>=5 && frame_no>=resume_at; if (resume_slot && resume_at && !restoring) menu_req=0;
        if (menu_req || restoring) state_shortcut=0;
        int direct=first_frame && !resume_slot ? state_shortcut : 0;
        if (menu_req || restoring || direct) {
            after_save=0;
            state_shortcut=0;
            speed_clock.deadline=0;
            resume_slot=0;
            framegen_reset(top_fg);
            card_pause(&playtime,now());
            do {
                const int from_picker=restoring;
                if (restoring) { undo_selected=0; state_action=M_LOAD; restoring=0; menu_req=0; }
                else if (direct) {
                    refresh_slots();
                    undo_selected=0;
                    state_action=direct==1?M_SAVE:M_LOAD;
                    state_status=0;
                } else {
                    if(tilt.enabled)tilt_center();
                    pause_active=1;
                    menu_run();
                    pause_active=0;
                }
                if (!state_action || quit_req) break;
                if (block_room_restore(state_action)) {
                    if(from_picker && automatic)leave(EXIT_AUTO_FAILED);
                    state_status=state_action=0;
                    pad_after_state(direct);
                    break;
                }
                const int load = state_action == M_LOAD;
                audio_pause(1);
                long before = rss_kb();
                double start = now();
                if (!load) mkdir(PEEL_DATA_ROOT "/states", 0755);
                const int undo=load && undo_selected;
                const int source=undo?1:from_picker && rescue_restore?2:0;
                const struct slot_info *info=undo?&undo_info:&slots.item[state_slot];
                struct slot_info quick;
                if(from_picker && rescue_restore) {
                    if(!slot_rescue_info(&checkpoint,&slots,meter.scale_mode) || !checkpoint.bytes) {
                        say("Emergency restore rejected");
                        leave(74);
                    }
                    info=&checkpoint;
                } else if(from_picker && quick_restore) {
                    if(!slot_quick_info(&quick,&slots,meter.scale_mode) || !quick.bytes || (slot_picture_read(&quick,&saved_picture)
                        && saved_picture.mode!=meter.scale_mode)) {say("Quick restore rejected");leave(restore_error);} /* the folder carries the mode; a missing or stale preview is not fatal */
                    info=&quick;
                }
                if (!load) mkdir(PEEL_SLOT_ROOT,0755);
                int mismatched=load && slot_picture_read(info,&saved_picture) &&
                               saved_picture.mode!=meter.scale_mode;
                int notice_src=-1;
                int rc;
                if (!slots_ready || !peel_state_v1_p) rc=6;
                else if (mismatched) rc=7;
                else if (load && !info->bytes) rc=1;
                else {
                    notice_src=notice_begin(load,source,direct,from_picker && quick_restore);
                    if (!load) rc=peel_state_v1_p(info->dir,game_path,0);
                    else rc=slot_protected_load(peel_state_v1_p,game_path,info,&undo_info,!from_picker && !undo);
                    if (load) say("Load source=%s result=%d",undo?"undo":from_picker && rescue_restore?"rescue":from_picker?"continue":"manual",rc);
                    if (load && !rc && from_picker && rescue_restore)rescue_loaded=1;
#ifdef PEEL_BACKGROUND_SAVE
                    else if (load && !rc && from_picker && quick_restore)background_resumed(&quick);
#endif
                    if (!rc) undo_selected=0;
                }
                if (!load && !rc) {
                    char path[320];
                    snprintf(path,sizeof path,"%s.thumb",info->path);
                    if (!have_picture || !slot_picture_write(info,&saved_picture)) unlink(path);
                }
                say("Slot %d mode=%u",undo?0:state_slot+1,meter.scale_mode);
                if (load && !rc) {
                    ach_reset(); // what the engine counted so far belongs to the old state
                    ff_on=0; // resume on the normal clock even if the slot was made during FF
                    pthread_mutex_lock(&mx);
                    meter.invalid=1;
                    pthread_mutex_unlock(&mx);
                }
                say("State %s result=%d %.2fs RSS=%ld -> %ld KiB", load ? "load" : "save",
                    rc, now() - start, before, rss_kb());
                // Never resume a partially deserialized system.
                notice_end(notice_src);
                if (rc == SLOT_RESTORE_FAILED || (from_picker && rc && rc!=SLOT_BUSY)) {
                    say("State restore interrupted, stopping core"); leave(from_picker?restore_error:74);
                }
                if (from_picker && rc==SLOT_BUSY) {
                    // Advance the core between attempts and recheck room state.
                    if (quick_restore || rescue_restore) { preserve_quick=1; preserve_from=frame_no; }
                    if (slot_resume_retry(rc,&resume_retries)) { resume_slot=state_slot+1; resume_at=frame_no+SLOT_RESUME_GAP; }
                    else if(automatic)leave(EXIT_AUTO_FAILED);
                    else notice_prepare(1,source,0,rc);
                    state_status=state_action=0;
                    framegen_reset(top_fg);
                    audio_pause(0);
                    pad_after_state(0);
                    break;
                }
                if (!rc) preserve_quick=0; // any completed load or save makes this session worth keeping
                framegen_reset(top_fg);
                audio_pause(0);
                state_status = load && !rc ? 0 : rc + 1;
                int mismatch=load && !rc ? plugin_state_notice() : 0;
                if (mismatch) {
                    plugin_report=0;
                    notice_render(0,0,0,1,plugin_message(mismatch,notice_language()));
                } else if(from_picker && quick_restore && !rc) {
                    notice_render(1,0,0,0,pm_pick(notice_language(),"Quick resume complete",
                        "빠른 이어하기 완료","已快速继续","已快速繼續"));
                } else if (direct || (load && !rc)) notice_prepare(load,source,0,rc);
                else { note.until=0; say("State notice %s slot=%d rc=%d",rc?"failed":"saved",state_slot+1,rc); }
                pad_after_state(direct);
                if (direct) {
                    state_status=state_action=0;
                    break;
                }
            } while (state_status && !quit_req);
            if (quit_req) break;
            if (first_frame) card_start(&playtime,now());
            sampler.trial=0;
            sampler.metrics.version=sampler.render.version=0;
            sampler.next=0;
            window.start=0;
            t_prev = now(); debt = 0; fps.frame=0;
        }
        if(after_save && (t_prev-after_save>6.0 || ff_active))after_save=0;
        if(after_save && t_prev-after_save>=5.0) {
            say("After checkpoint fps=%.1f under=%ld dropped_ms=%ld stretched_ms=%ld available_kib=%ld",
                (frame_no-save_frame)/(t_prev-after_save),a_under-save_under,
                (a_drop-save_drop)/48,(a_stretch-save_stretch)/48,rescue_available());
            after_save=0;
        }
        // A checkpoint is independent of manual slots, Undo and Quick Resume.
        // Wait for an initialized game and never straddle a pending restore.
#ifdef PEEL_BACKGROUND_SAVE
        background_collect();
#else
        if(rescue_pending) {
            int rc=state_finish_p(0);
            if(rc!=-2) {
                rescue_pending=0;
                rescue_result(&pressure,rc,now());
                save_status_end(rc);
                say("Emergency save committed result=%d %.2fs available_kib=%ld",rc,now()-rescue_began,rescue_available());
                if(!rc)rescue_written=1;
                notice_render(0,0,0,rc,rescue_text(rc));
            }
        }
#endif
        if(rescue_enabled && !rescue_pending && first_frame && frame_no>=60 && !resume_slot && !quit_req &&
           t_prev>=pressure.next && !keyboard_pending()) {
            long reserve, kb=rescue_memory(&reserve);
            double played=playtime.elapsed+(playtime.running ? t_prev-playtime.start : 0);
            if(rescue_pressure(&pressure,kb,reserve,t_prev,played) && !room_load_warning()) {
                card_pause(&playtime,now());
                audio_pause(1);
                framegen_reset(top_fg);
                double start=now(), start_cpu=tcpu();
                say("Emergency save begin frame=%ld available_kib=%ld graphics_reserve_kib=%ld mode=%u",frame_no,kb,reserve,meter.scale_mode);
                int rc=rescue_start(peel_state_v1_p,state_begin_p);
                rescue_began=start;
                if(!rescue_pending) {
                    rescue_result(&pressure,rc,now());
                    // A busy core did not start a write and is asked again.
                    save_status_end(pressure.retries?0:rc);
                }
                say("Emergency save result=%d %.2fs available_kib=%ld",rc,now()-start,rescue_available());
                if(!rc && !rescue_pending)rescue_written=1;
                if(quit_req)break;
                if(!pressure.retries && !rescue_pending)notice_render(0,0,0,rc,rescue_text(rc));
                // The first frames after serialization can refill renderer caches.
                // Start at the normal target rather than the underrun threshold.
                audio_resume(a_target);
                card_start(&playtime,now());
                pthread_mutex_lock(&mx);
                meter.invalid=1;
                pthread_mutex_unlock(&mx);
                speed_clock.deadline=0;
                sampler.trial=0;
                window.start=0;
                t_prev=now(); debt=0; fps.frame=0;
                if(diagnostic_enabled && !rc) {
                    after_save=t_prev;save_frame=frame_no;
                    save_under=a_under;save_drop=a_drop;save_stretch=a_stretch;
                }
                seg_t0+=t_prev-start;
                seg_cpu0+=tcpu()-start_cpu;
            }
        }
#ifdef PEEL_STORM_HEADER
        if(storm_limit>0 && first_frame && !resume_slot && !quit_req &&
           t_prev>=storm.next && !keyboard_pending()) {
            long long rate=storm_sample(&storm,storm_read(),t_prev,storm_limit);
            if(rate) {
                card_pause(&playtime,now());
                audio_pause(1);
                framegen_reset(top_fg);
                double start=now(), start_cpu=tcpu();
                say("Display interrupt storm rate=%lld frame=%ld restart=%d",rate,frame_no,storm.tries+1);
                int dark, e=storm_clear(&dark,storm_limit);
                storm_done(&storm);
                say("Display storm result=%d plane=%u %.0f ms",e,scr[0].plane,(now()-start)*1000);
                // Leave through the normal path so the game and Quick Resume are saved.
                if(dark) { quit_req=1; break; }
                audio_resume(a_target);
                card_start(&playtime,now());
                pthread_mutex_lock(&mx);
                meter.invalid=1;
                pthread_mutex_unlock(&mx);
                speed_clock.deadline=0;
                sampler.trial=0;
                window.start=0;
                t_prev=now(); debt=0; fps.frame=0;
                seg_t0+=t_prev-start;
                seg_cpu0+=tcpu()-start_cpu;
            }
        }
#endif
        if (probe_at && frame_no == probe_at) {
            long r0 = rss_kb(); double a = now(); size_t sz = retro_serialize_size_p();
            say("상태 저장 크기 %.1f MB, 재는 데 %.0f ms, RSS %ld -> %ld MB", sz / 1048576.0, (now() - a) * 1000, r0 / 1024, rss_kb() / 1024);
            t_prev = now(); debt = 0;
        }
        // Latch at a frame boundary. Input polling can toggle FF during retro_run.
        // The clock governor, audio callback and presenter must see the same mode.
        if(ff_active!=!!ff_on)
            diagnostic_sample(&window,now(),frame_no,av.timing.fps,!!ff_on,&sampler,0);
        if (ff_active!=!!ff_on) {
            ff_active=!!ff_on;
            speed_clock.deadline=0;
            t_prev=now(); debt=0; fps.frame=0;
            if (ff_active) {
                ff_start=t_prev; ff_first=frame_no;
                ff_dupes=dupes; ff_audio=a_frames; ff_log=t_prev+5; ff_peak_ms=0;
            }
            else { audio_pause(1); audio_pause(0); }
            say("FF %s cap=%s frame=%ld elapsed=%.2f frames=%ld peak_ms=%.1f",ff_active?"start":"stop",
                ff_caps[ff_limit],frame_no,t_prev-ff_start,frame_no-ff_first,ff_peak_ms);
            checkpoint_log();
        }
        if (ff_active || first_fps!=fps_on) {
            pthread_mutex_lock(&mx); meter.invalid=1; pthread_mutex_unlock(&mx);
        }
        // The legacy policy applies phase correction before input sampling. The next image
        // still has a refresh to render after a repeated frame.
        if (vk_direct && !presenter_cadence && repeat_at == frame_no && !ff_active && !clock_pacing &&
            !nodrop && !full_wait && !top_fg && debt <= 0.1 * period) {
            pthread_mutex_lock(&mx);
            const double last = top_flip_frame == frame_no-1 ? flip_ts : 0;
            pthread_mutex_unlock(&mx);
            const double t = now();
            const double wait = repeat_slack(period, t-last, t_prev + period - debt - t);
            if (wait > 0) {
                struct timespec ts = {0, (long)(wait * 1e9)};
                nanosleep(&ts, NULL);
            }
        }
#ifdef PEEL_PRESENTER_CADENCE
        // Remember repeats even on a late iteration that skipped the idle wait.
        const int was_repeat=frame_no>0 && !got_frame;
#endif
        got_frame = 0;
        double t0 = now();
        audio_deadline = !vk_direct && !ff_active && !clock_pacing && !nodrop && !full_wait && !top_fg
                       ? t_prev + period - (debt > 0 ? debt : 0) : 0;
        retro_run_p();
        if (video_playing) {
            int playing = !ff_active && video_playing();
            if (playing != video_active) {
                video_active = playing;
                video_start_samples = playing ? (long)(2 * a_in_rate) : 0;
            }
        }
        audio_deadline = 0;
        double t1 = now(), dt = t1 - t0;
        if (!resume_slot) ach_frame(); // not the boot that a restored state is about to replace
        // Hardware context reset can leave the loader pending until the first run returns.
        if (!frame_no && (getenv("PEEL_PLUGIN_MISSING") || selected_plugin)) {
            plugin_rc=plugin_start_status();
            plugin_report=1;
            say("3GX launch result=%u",plugin_rc);
        }
        // A rejected start stub stops the guest while retro_run keeps returning.
        if (selected_plugin && plugin_rejected(frame_no,plugin_rc)) {
            plugin_rc=13;
            manual_quit=0;
            quit_req=1;
            break;
        }
        const int sampled=panel_metrics && t1>=sampler.next;
        if(sampled) panel_poll(&sampler,&meter,&mx,t1);
        diagnostic_sample(&window,t1,frame_no+1,av.timing.fps,ff_active,&sampler,0);
        if(fps_on==3) {
            int ms=dt>1?1000:(int)(dt*1000+0.5);
            hud.ms[hud.head]=ms;hud.head=(hud.head+1)%16;
            if(ms>hud.peak)hud.peak=ms;
            if(t1-hud.start>=1) {
                double cpu=tcpu();
                hud.ram=(int)(rss_kb()/1024);
                hud.last_peak=hud.peak;hud.peak=0;
                uint64_t blocked=meter.panels.shader_us,wait=meter.panels.wait_us;
                hud.hint=hud.start?hud_hint(hud_cooling(),blocked-hud.blocked,wait-hud.wait,
                                           (cpu-hud.cpu)/(t1-hud.start)):0;
                hud.start=t1;hud.cpu=cpu;hud.blocked=blocked;hud.wait=wait;
            }
        } else if(hud.start)memset(&hud,0,sizeof hud);
        if (!ff_active && t1>=checkpoint_at) {
            memory_sample(first_frame?"play":"waiting");
            checkpoint_log();
            checkpoint_at=t1+30;
        }
        frame_no++;
        if (max_frames && frame_no >= max_frames) quit_req = 1;
        if (shot_at) { char b[24]; snprintf(b, sizeof b, "%ld", frame_no); const char *q = strstr(shot_at, b); size_t bl = strlen(b);
            if (q && (q == shot_at || q[-1] == ',') && (q[bl] == ',' || !q[bl])) shot_req = 1; }
        if (dbg_in && (pad_state() != dbg_pad || t_down != dbg_touch || (t_down && frame_no % 30 == 0))) {
            dbg_pad = pad_state(); dbg_touch = t_down;
            int sx, sy, sw, sh; screen_rect(1, &sx, &sy, &sw, &sh);
            double fx = (input_state(0, RETRO_DEVICE_POINTER, 0, 0) + 0x7fff) / (double)0xfffe * FW - sx, fy = (input_state(0, RETRO_DEVICE_POINTER, 0, 1) + 0x7fff) / (double)0xfffe * FH - sy;
            say("입력: 프레임 %ld 패드 %04x F %d 스틱 %d,%d %d,%d 터치 %d 패널(%d,%d) -> 3DS 아래 화면(%.1f,%.1f)", frame_no, dbg_pad, f_held, stick[0], stick[1], stick[2], stick[3], t_down, t_x, t_y, fx, fy);
        }
        if (trf) fprintf(trf, "R %ld %.4f %.2f %d\n", frame_no, t0 - t_start, dt * 1000, got_frame);
        seg_run += dt; if (dt > seg_max) seg_max = dt; if (dt > period) seg_over++; if (dt > 2 * period) { seg_over33++; tot_over33++; }
        if (!fps_on) fps.frame=0;
        else if (!fps.frame || (sampled && t1-fps.time>=0.5) || (!panel_metrics && t1-fps.time>=1)) {
            // Reuse the one-second panel sample, including on Vulkan repeats.
            struct peel_metrics core_sample=sampled ? sampler.metrics : panel_read_core(&sampler);
            fps_sample(&fps,t1,frame_no,core_sample.version!=0,core_sample.game_frames);
            if (trf) fprintf(trf,"HUD %ld %d %.3f %llu\n",frame_no,fps.game,fps.rate,
                             (unsigned long long)fps.swaps);
        }
        unsigned hb = (unsigned)(dt * 20000); hist[hb > NH ? NH : hb]++;
        int waited = 0;
        double d = debt + (now() - t_prev) - period;
        if (got_frame && ((int)vid_w != FW || (int)vid_h != FH)) {
            new_geom_w = vid_w; new_geom_h = vid_h;
        }
        enum framegen_output output = got_frame ? FG_REAL : FG_HOLD;
        if (top_fg) {
            if (ff_active || (new_geom_w && (new_geom_w != FW || new_geom_h != FH))
                || now() - t_prev > 3 * period) {
                framegen_reset(top_fg);
            } else {
                output = framegen_tick(top_fg, bufs[cur].fbo, frame_no, got_frame);
            }
            if (trf) fprintf(trf, "G %ld %d\n", frame_no, output);
        }
        if (output != FG_HOLD) {
            // The core has already changed the projection of this frame.
            // Keep the user's original fit choice for the next Off launch.
            if (vert_status) {
                int active = !!vert_status();
                if (active != vert_active) {
                    pthread_mutex_lock(&mx);
                    vert_active = active;
                    fit_mode = active ? FIT_STRETCH : FIT_ASPECT;
                    if (!fixed_top) need_rects = 1;
                    pthread_mutex_unlock(&mx);
                    say("Vert+ %s frame %ld", active ? "4:3" : "5:3", frame_no);
                }
            }
            if (fit_notice_pending) notice_fit();
            if (resume_fallback && frame_no>=3 && !note.until) {
                resume_fallback=0;
                notice_render(0,0,0,1,pm_pick(notice_language(),"Resume failed. Quick save off this run.",
                    "복원 실패 · 이번 실행은 빠른 저장 꺼짐","恢复失败，本次关闭快速保存","還原失敗，本次關閉快速儲存"));
            }
            if (plugin_report && frame_no>=3 && !note.until) {
                notice_render(0,0,0,plugin_rc!=0,plugin_message(plugin_rc,notice_language()));
                plugin_report=0;
            }
            // After the restore, whose own notices come first.
            if (!save_report && frame_no>=60 && !resume_slot) {
                struct save_status last;
                save_report=3;
                if (!slots_ready) refresh_slots();
                if (!rescue_pending && save_status_take(&last)) {
                    say("Last automatic save state=%c code=%d",last.state,last.code);
                    snprintf(save_reason,sizeof save_reason,"%s",save_status_text(last,notice_language()));
                    save_report=1;
                }
            }
            if (save_report<3 && save_report && !note.until && !fit_notice_pending) {
                char latest[96];
                if (save_report==2) save_status_latest(latest,sizeof latest,notice_language());
                notice_render(0,0,0,save_report==1,save_report==1?save_reason:latest);
                if (note.w) note.until=now()+4;
                ++save_report;
            }
            if (frame_no>=3 && !resume_slot) ach_notice();
            volume_tick(&volume_osd,t1);
            if (rec_req) {
                rec_req = 0;
                if (!vk_direct) rec_toggle();
                else notice_render(0,0,0,1,pm_pick(notice_language(),"Recording needs OpenGL","녹화는 OpenGL에서만 됩니다","录制仅支持 OpenGL","錄製僅支援 OpenGL"));
            }
#ifdef PEEL_CAMERA_FILE
            if (dev_req == 3) { dev_req = 0; camera_show(PEEL_CAMERA_FILE); }
#endif
            if (dev_req) { int d = dev_req; dev_req = 0; if (d == 1) camera_next(); else amiibo_next(); }
            if (!vk_direct) rec_capture(cur);                                  // before the notice and FPS overlays
            if (note.until) notice_draw();
            int capture_overlay=shot_req && ctl_shot && getenv("PEEL_SHOT_OVERLAY");
            if (shot_req && !capture_overlay) { int test = shot_at != NULL || ctl_shot; shot_req = 0; ctl_shot = 0; screenshot(cur, test); }
            if (trace_images == 1 && !vk_direct) trace_top_image(cur);
            bufs[cur].hud_rows=0;
            if (vk_direct && !fps_on) ov_off(0);
            if (vk_direct && !note.until) ov_off(1);
            if (fps_on) fps_draw(fps.game, fps.rate, av.timing.fps);
            if (capture_overlay) { shot_req=0; ctl_shot=0; screenshot(cur,1); }
            const double w0 = trf ? now() : 0;
            platform_compose(cur);
            const double w1 = trf ? now() : 0;
            if (!vk_direct) { glFlush(); rec_flushed(); }
            // A heavy 3D frame followed by a cheap update is the common
            // overwrite case. Give the ready buffer the *current* slack,
            // even if the previous run missed its refresh. publish checks
            // the deadline again after composition and under the lock.
            const int spare = !vk_direct && !ff_active && !clock_pacing && !nodrop && !full_wait && !top_fg &&
                              dt < period && d < 0;
#ifdef PEEL_PRESENTER_CADENCE
            pub_repeat = presenter_cadence && was_repeat && !ff_active && !clock_pacing &&
                         !nodrop && !full_wait && !top_fg && debt<period;
#endif
            pub_frame = frame_no;
            publish(t0, spare ? t_prev + period - debt : 0);
            const double w2 = trf ? now() : 0;
            if (!ff_active && clock_pacing) ff_wait(t_prev+period-debt);
            else if (!ff_active && (nodrop || d <= 0.5 * period)) {
                // PEEL_PRESENT_WAIT=full restores the unbounded (250 ms) wait of v0.2.0.
                // Give an on-time automatic-scale frame one refresh of lag before
                // catching up. Keep the half-period gate above for late frames.
                double lag = 0.5 * period;
                if (!vk_direct && dt <= period) {
                    if (meter.scale_mode) lag = period;
                    else if (!top_fg && d < 0 && dt < 0.55 * period) lag = 0.8 * period;
                }
                wait_taken(nodrop || full_wait ? 1 : lag - (debt + (now() - t_prev) - period));
                waited = 1;
            }
            if (trf) fprintf(trf, "W %ld %.2f %.2f %.2f\n", frame_no, (w1 - w0) * 1000, (w2 - w1) * 1000, (now() - w2) * 1000);
            if (waited && !nodrop && !full_wait && !top_fg) {
                if (!vk_direct) {
                    align_next_poll(d, prev_run, dt);
                } else if (repeat_at >= 0 && frame_no - repeat_at == 2 && d < -0.2 * period &&
                           prev_run < 0.55 * period && dt < 0.8 * period) {
                    // A short/long pair after a repeat often precedes another
                    // short frame. Use its measured cost to poll closer to scanout.
                    align_next_poll(d, prev_run, prev_run);
                } else if (repeat_at >= 0 && frame_no - repeat_at <= 3 && d < 0 &&
                           prev_run < 0.8 * period && dt < 0.8 * period && prev_run + dt < period) {
                    // Direct scanout can alternate short and long submissions.
                    // Pace the pair together, only with an image already queued.
                    const double pair = (prev_run + dt) * 0.5;
                    align_next_poll(d, pair, pair);
                }
            }
            if (!first_frame && shown) {
                first_frame = now() - t_start;
                card_start(&playtime,t_start+first_frame);
                say("첫 화면 %.2f s", first_frame);
                renderer_shown();
                memory_sample("first-frame");
            }
            if (pin && !pinned && frame_no > 120) { pinned = 1; pin_threads(pin); }
        } else if (d < 0 && !ff_active) {                                    // 코어가 새 그림을 안 냄: 일정보다 앞서 있으면 쉰다
            if (vk_direct && !got_frame) repeat_at=frame_no;
            struct timespec ts = {0, (long)(-d * 1e9)}; nanosleep(&ts, NULL);
        }
        if (ff_active) {
            if (dt*1000>ff_peak_ms) ff_peak_ms=dt*1000;
            if (t1>=ff_log) {
                say("FF sample cap=%s frames=%ld dupes=%ld audio=%ld elapsed=%.2f peak_ms=%.1f",
                    ff_caps[ff_limit],frame_no-ff_first,dupes-ff_dupes,a_frames-ff_audio,t1-ff_start,ff_peak_ms);
                checkpoint_log();
                ff_log=t1+5;
            }
            ff_wait(ff_deadline(&speed_clock,ff_limit,av.timing.fps,t0,now()));
        }
        prev_run = waited ? dt : period;
        { double t = now(); debt += (t - t_prev) - period; t_prev = t; }
        if (ff_active) debt = 0;
        if (debt > 3 * period) { debt = 0; resync++; }                  // 크게 밀렸으면 따라잡기를 포기 (빨리 감기 방지)
        if (debt < -period) debt = -period;
        if (waited) debt *= 0.98;                                        // 제때 가는 동안은 패널 주사에 맞춘다 (시계 오차 흡수)
        if (new_geom_w && (new_geom_w != FW || new_geom_h != FH) && got_frame) {
            say("프레임 크기 바뀜 %dx%d -> %dx%d", FW, FH, new_geom_w, new_geom_h);
            presenter_stop(); meter_break(&meter); meter.invalid=1;
            framegen_destroy(top_fg); top_fg = NULL;
            if (vk_direct) pthread_mutex_lock(&vk_mx);
            for (int i = 0; i < NBUF; i++) buf_free(&bufs[i]);
            if (depth_rb) { glDeleteRenderbuffers(1, &depth_rb); depth_rb = 0; }
            bufs_make(new_geom_w, new_geom_h);
            if (vk_direct) pthread_mutex_unlock(&vk_mx);
            b_front = -1; modeset_done = 0;
            if (present(0)) die("화면을 다시 못 켬: %s", strerror(errno));
            cur = 1; presenter_start();
        }
        new_geom_w = new_geom_h = 0;
        if (seg && frame_no % seg == 0) {
            double t = now(), c = tcpu();
            char line[560];
            snprintf(line, sizeof line, "seg %6ld  emu %5.1f fps  shown %3ld drop %3ld dupe %3ld missvbl %3ld flips %3ld  run avg %5.2f max %6.1f ms  over %3ld/%d  maincpu %4.1f%%  commit %.3f ms  rss %ld MB  under %ld adrop %ld resync %ld  lat %.1f  botphase %.1f  over33 %ld hitch %ld maxgap %u  stretch %ld ms",
                     frame_no, seg / (t - seg_t0), shown - seg_shown0, dropped - seg_drop0, dupes - seg_dupe0, missed_vbl - seg_miss0, flips - seg_flip0,
                     seg_run * 1000 / seg, seg_max * 1000, seg_over, seg, (c - seg_cpu0) / (t - seg_t0) * 100,
                     (commit_cost - seg_commit0) * 1000 / (shown - seg_shown0 ? shown - seg_shown0 : 1), rss_kb() / 1024, a_under, a_drop / 48, resync, lat_n ? lat_sum * 1000 / lat_n : 0.0, (bot_ts - flip_ts) * 1000,
                     seg_over33, hitches - seg_hitch0, gap_max, (a_stretch - seg_str0) / 48);
            seg_over33 = 0; seg_hitch0 = hitches; gap_max = 0; seg_str0 = a_stretch;
            lat_sum = 0; lat_n = 0;
            say("%s", line);
            if (stf) { fprintf(stf, "%.2f %s\n", t - t_start, line); fflush(stf); }
            seg_t0 = t; seg_cpu0 = c; seg_run = seg_max = 0; seg_over = 0; seg_shown0 = shown; seg_drop0 = dropped; seg_dupe0 = dupes;
            seg_miss0 = missed_vbl; seg_flip0 = flips; seg_commit0 = commit_cost;
        }
    }
    // 끝: 세이브는 코어가 unload/deinit 에서 쓴다
    double t_end = now();
    memory_sample("exit");
    diagnostic_sample(&window,t_end,frame_no,av.timing.fps,ff_active,&sampler,1);
    if (ff_active) say("FF exit cap=%s frame=%ld elapsed=%.2f frames=%ld peak_ms=%.1f",
                       ff_caps[ff_limit],frame_no,t_end-ff_start,frame_no-ff_first,ff_peak_ms);
    if (selected_plugin && (plugin_rc==13 || plugin_start_status()==13)) say("3GX checksum rejected");
    card_pause(&playtime,t_end);
    say("종료 요청. 프레임 %ld, 보여 준 것 %ld, 버린 것 %ld, 코어가 안 낸 것 %ld, 놓친 주사 %ld, 50ms 넘게 멈춘 화면 %ld, 33ms 넘긴 프레임 %ld, 소리 끊김 %ld, 늘여 붙인 소리 %ld ms, 버린 소리 %ld ms",
        frame_no, shown, dropped, dupes, missed_vbl, hitches, tot_over33, a_under, a_stretch / 48, a_drop / 48);
    long tot = 0, acc = 0; for (int i = 0; i <= NH; i++) tot += hist[i];
    double p50 = 0, p99 = 0; for (int i = 0; i <= NH; i++) { acc += hist[i]; if (!p50 && acc >= tot / 2) p50 = i * 0.05; if (!p99 && acc >= tot * 99 / 100) { p99 = i * 0.05; break; } }
    struct rusage ru; getrusage(RUSAGE_SELF, &ru);
    say("retro_run p50 %.2f ms p99 %.2f ms, 평균 %.1f fps, maxrss %ld MB, cpu %.1f s user %.1f s sys, 첫 화면 %.2f s", p50, p99, frame_no / (t_end - t_start - first_frame),
        ru.ru_maxrss / 1024, ru.ru_utime.tv_sec + ru.ru_utime.tv_usec * 1e-6, ru.ru_stime.tv_sec + ru.ru_stime.tv_usec * 1e-6, first_frame);
    if (stf) fclose(stf);
#ifdef PEEL_IDLE_HEADER
    idle_wake(&dim);
#endif
    alarm(8);                                // 코어 정리가 멈추면 그냥 끝낸다
    const int quick_enabled=!strcmp(envs("PEEL_QUICK_SAVE","0"),"1");
    const int sleep_shutdown=!manual_quit && sleep_poweroff("/run/banana/away");
    presenter_stop();
    int sleep_save=0;
    long save_kb=0;
    if (sleep_shutdown) {
        long kb=rescue_available();
#ifdef __GLIBC__
        if (quick_enabled && kb>0 && kb<RESCUE_MIN) {
            malloc_trim(0);
            kb=rescue_available();
        }
#endif
        const char *skip=sleep_save_skip(kb,(struct sleep_save_status){
            .enabled=quick_enabled, .restarting=restart_game, .restoring=resume_slot,
            .preserve=preserve_quick, .plugin=plugin_rc!=0, .retry=*envs("PEEL_RETRY","")!=0,
            .ready=first_frame && frame_no>=5, .keyboard=keyboard_pending()
        });
        if (skip) {
            say("Sleep shutdown quick save skipped reason=%s available_kib=%ld",skip,kb);
            // Only what the player would not expect. The other reasons keep an earlier state on purpose.
            if (!strcmp(skip,"low-memory") || !strcmp(skip,"memory-unknown")) save_status_write('f',SAVE_SKIP_MEMORY);
            else if (!strcmp(skip,"keyboard")) save_status_write('f',SAVE_SKIP_OTHER);
        } else {
            say("Sleep shutdown quick save begin available_kib=%ld",kb);
            save_kb=kb;
            sleep_save=1;
        }
    }
    int quick_failed=0;
    if(sleep_save || (manual_quit && (!preserve_quick || frame_no-preserve_from>=10800) &&
       !keyboard_pending() && first_frame && quick_enabled)) {
        // The OS allows ten seconds in total. Keep the original eight-second
        // watchdog running through the atomic state write and core teardown.
        if (!sleep_save) alarm(45);
        double started=now();
        // The watchdog ends the process without writing the log out.
        if (sleep_save) log_drain(logf_,200);
        save_status_begin(sleep_save);
        quick_failed=quick_save(peel_state_v1_p,sleep_save?save_kb:rescue_available());
        save_status_end(quick_failed);
        if (sleep_save && !quick_failed && now()-started>=SLEEP_SAVE_SLOW_SECONDS) save_status_write('f',SAVE_SLEEP_SLOW);
        say("Quick save result=%d mode=%u",quick_failed,meter.scale_mode);
        if (sleep_save) say("Sleep shutdown quick save result=%d elapsed=%.3f available_kib=%ld",
                            quick_failed,now()-started,rescue_available());
        else alarm(8);
        if (sleep_save) log_drain(logf_,200);
    }
    if (rescue_pending) {
        // The core keeps its commit until asked. A power-off keeps the short limit.
        if (!sleep_shutdown) alarm(45);
        int rc=state_finish_p(1);
        rescue_pending=0;
        if (!rc) rescue_written=1;
        // A later quick save has already replaced the record.
        if (rc || !quick_failed) save_status_end(rc);
        say("Emergency save committed at exit result=%d %.2fs",rc,now()-rescue_began);
        if (!sleep_shutdown) alarm(8);
    }
    if (diagnostic_enabled && pcm) {
        meter.audio_measured=1;
        meter.audio_recoveries=a_under;
        meter.audio_drop_ms=a_drop/48;
        meter.audio_stretch_ms=a_stretch/48;
    }
    const struct panel_sample* panel=&meter.panels;
    say("Panels top=%llu bottom=%llu inputs=%llu poll_us=%lld cpu=%d gpu=%d",
        (unsigned long long)meter.run.gaps,(unsigned long long)panel->gaps,
        (unsigned long long)panel->inputs,panel->inputs?(long long)(panel->lag_us/panel->inputs):-1,
        (int)panel->cpu_plus_one-1,(int)panel->gpu_plus_one-1);
    if (rec.on) rec_toggle();                       // close the recording while GL is still there
    if (trf) {
        fprintf(trf, "P %ld %ld\n", ready_attempts, ready_taken);
        fprintf(trf, "U %ld %ld\n", audio_retries, audio_recovered);
        fclose(trf); trf = NULL;
    }           // 화면 스레드가 멈춘 뒤에 닫는다
    if (pcm) { snd_pcm_drop(pcm); snd_pcm_close(pcm); }
    framegen_destroy(top_fg);
    if (have_hw && hw.context_destroy) hw.context_destroy();
    if (scale_status) meter.scale_status=scale_status();
    ach_close();
    retro_unload_game_p(); retro_deinit_p();
    say("코어 정리 끝");
    for (int i=0; i<2; ++i) {
        unsigned long n=__atomic_load_n(&apt_notices[i], __ATOMIC_RELAXED);
        if (n>4) say("AppletUtility %d repeated warnings suppressed=%lu", i?7:4, n-4);
    }
    unsigned long notices=__atomic_load_n(&srv_notices, __ATOMIC_RELAXED);
    if (notices>4) say("PublishToSubscriber 0x216 repeated warnings suppressed=%lu", notices-4);
    if (vk_direct) say("Vulkan frames %ld, with a fence %ld, stale %ld", vk_frames, vk_fenced, vk_stale);
    // 플레인을 원래대로(뒤집기 없음) 돌려놓고 화면 장치를 닫는다: 메뉴가 다시 가져간다
    drmModeAtomicReq *r = drmModeAtomicAlloc();
    for (int s = 0; s < 2; s++) {
        drmModeAtomicAddProperty(r, scr[s].plane, scr[s].p_fb, 0); drmModeAtomicAddProperty(r, scr[s].plane, scr[s].p_crtc, 0);
        if (scr[s].p_rot && scr[s].rot_0) drmModeAtomicAddProperty(r, scr[s].plane, scr[s].p_rot, scr[s].rot_0);
    }
    platform_release(r);
    screen_idle_active(&idle,0);
    drmDropMaster(drm_fd); close(drm_fd);
    // Storage accounting gets its own bounded window after core teardown.
    alarm(8);
    if (card_profile && playtime.elapsed>=1 && !card_commit(card_profile,(unsigned long long)playtime.elapsed))
        say("Unable to record play time");
    fflush(stderr);
    meter.external_stop=!manual_quit;
    if (manual_quit && frame_no>0 && shown>0 && playtime.elapsed>=1) say("[session] played");
    if (card_profile) {
        const char* result=lab_finish(&meter,shader_tail(metrics_fd));
        if (!result) say("Unable to record performance");
        else if (diagnostic_enabled) say("Diagnosis v1 result=%s holds_100ms=%llu",
                                        result,(unsigned long long)meter.run.holds);
    }
    // A signal, crash, failed restore or failed quick save must leave the
    // rescue point available. Never retire a slot ignored at launch.
    if(manual_quit && !quick_failed && (rescue_written || rescue_loaded) && checkpoint.path[0])
        unlink(checkpoint.path);
#ifdef PEEL_BACKGROUND_SAVE
    if((manual_quit || restart_game) && !quick_failed)background_retire();
#endif
    say("clean exit");
    leave(restart_game?EXIT_RESTART_GAME:quick_failed?75:0);
}
