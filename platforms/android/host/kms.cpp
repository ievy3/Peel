// SPDX-License-Identifier: GPL-3.0-or-later
// A display device with two panels of the same size, shown inside one Android window or two.
// Peel commits planes and waits for page flips as on a handheld. The compositor thread wakes with the
// display, draws the committed planes and then reports the flip.
#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <EGL/egl.h>
#define EGL_EGLEXT_PROTOTYPES
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <android/choreographer.h>
#include <android/hardware_buffer.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_window.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/dma-buf.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/prctl.h>
#include <unistd.h>
#include "kms.h"
#include "xf86drm.h"
#include "xf86drmMode.h"
#include "drm_fourcc.h"
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "Peel", __VA_ARGS__)

struct gbm_bo { AHardwareBuffer *ahb; uint32_t handle; int w, h; };

namespace {
// Memory that a program writes with the CPU (menus). Freed once the handle, the framebuffer and the mapping are gone.
struct Dumb {
    uint8_t *px = nullptr;
    size_t size = 0;
    uint32_t w = 0, h = 0, pitch = 0;
    // A buffer that Vulkan draws into. px then only holds what the CPU asked to read.
    AHardwareBuffer *ahb = nullptr;
    int fd = -1;
    ~Dumb() { if (px) munmap(px, size); if (ahb) AHardwareBuffer_release(ahb); }
};
struct Fb {
    uint32_t w = 0, h = 0;
    std::shared_ptr<Dumb> dumb;
    AHardwareBuffer *ahb = nullptr;
    EGLSyncKHR sync = EGL_NO_SYNC_KHR;
    int fence = -1; // of the Vulkan copy into it
    // Only the compositor thread uses these.
    GLuint tex = 0;
    EGLImageKHR image = EGL_NO_IMAGE_KHR;
    std::vector<uint8_t> copy; // what the texture holds
    AHardwareBuffer *gpu() const { return ahb ? ahb : dumb ? dumb->ahb : nullptr; }
    ~Fb() { if (ahb) AHardwareBuffer_release(ahb); if (fence >= 0) close(fence); }
};
enum Prop : uint32_t {
    P_FB = 100, P_CRTC, P_SX, P_SY, P_SW, P_SH, P_X, P_Y, P_W, P_H, P_ROT, P_FENCE, P_TYPE, P_MODE, P_ACTIVE, P_END
};
const char *const propName[] = {"FB_ID","CRTC_ID","SRC_X","SRC_Y","SRC_W","SRC_H","CRTC_X","CRTC_Y",
                                "CRTC_W","CRTC_H","rotation","IN_FENCE_FD","type","MODE_ID","ACTIVE"};
constexpr uint32_t CRTC = 10, CONN = 20, ENC = 30, PLANE = 40;
constexpr uint64_t REFLECT_Y = 1u << 5;
struct Plane { uint32_t fb = 0, crtc = 0; uint64_t v[P_END - 100] = {}; };

std::mutex mx;
std::condition_variable cv;
int panelW = 1024, panelH = 768;
double refresh = 60, displayHz = 60;
// Nanoseconds between two refreshes of a panel on a display with one every `interval`
double panelStep(double interval) {
    const double wanted = 1e9 / 60, step = std::max(1., std::round(wanted / interval)) * interval;
    return std::abs(step / wanted - 1) < .02 ? step : wanted;
}
int events[2] = {-1, -1}; // [0] is what the program polls
std::map<uint32_t, std::shared_ptr<Dumb>> dumbs;
std::map<uint32_t, gbm_bo *> bos;
std::map<uint32_t, std::shared_ptr<Fb>> fbs;
std::vector<std::shared_ptr<Fb>> retired;
std::vector<std::shared_ptr<Dumb>> mapped;
uint32_t nextId = 1000;
Plane planes[2];
bool dirty = false, flipWanted = false, rescan = true;
uint64_t committed = 0, composed = 0;
kms_layout layout{};
bool haveLayout = false;
ANativeWindow *windows[2] = {};
bool windowChanged[2] = {};
std::thread compositor;
std::atomic<ALooper *> looper{nullptr}; // of the compositor
bool started = false;
unsigned sequence = 0;
std::atomic<bool> pageShown{false};

EGLDisplay display() {
    static EGLDisplay d = [] {
        auto x = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        eglInitialize(x, nullptr, nullptr);
        return x;
    }();
    return d;
}

int outputOf(int panel, bool page) { return layout.two ? page || !layout.turned ? panel : 1 - panel : 0; }

struct Box { double x, y, w, h; };
// The size of the upper page's rectangle, in pixels of a panel that is as wide or as high.
void upperSize(int &w, int &h) {
    const kms_rect &r = layout.page[0];
    w = panelW; h = panelH;
    if (r.w <= 0 || r.h <= 0) return;
    // Within a few pixels of 4:3 it is a panel like the other.
    if (r.h * panelW > (panelH + 8) * r.w) h = int(int64_t(panelW) * r.h / r.w) & ~1;
    else if (r.w * panelH > (panelW + 8) * r.h) w = int(int64_t(panelH) * r.w / r.h) & ~1;
}
// A page has the size of the panel, or already that of a rectangle which has just changed.
Box ofPage(const kms_rect &r, double w, double h) {
    const double k = std::min(r.w / w, r.h / h);
    return {r.x + (r.w - w * k) / 2, r.y + (r.h - h * k) / 2, w * k, h * k};
}
Box inPanel(const Plane &p, const kms_rect &r) {
    int uw, uh;
    upperSize(uw, uh);
    if (&r == &layout.page[0] && (uw != panelW || uh != panelH)) {
        const double W = std::max<double>(panelW, double(p.v[P_W - 100])), H = std::max<double>(panelH, double(p.v[P_H - 100]));
        const Box b = ofPage(r, W, H);
        const double k = b.w / W;
        return {b.x + int32_t(p.v[P_X - 100]) * k, b.y + int32_t(p.v[P_Y - 100]) * k, p.v[P_W - 100] * k, p.v[P_H - 100] * k};
    }
    const double kx = double(r.w) / panelW, ky = double(r.h) / panelH;
    return {r.x + int32_t(p.v[P_X - 100]) * kx, r.y + int32_t(p.v[P_Y - 100]) * ky, p.v[P_W - 100] * kx, p.v[P_H - 100] * ky};
}
// While playing, the rectangle belongs to the picture and not to the panel around it.
Box fitted(const Plane &p, const kms_rect &r) {
    const double w = double(p.v[P_W - 100]), h = double(p.v[P_H - 100]);
    if (w <= 0 || h <= 0) return {};
    const double k = std::min(r.w / w, r.h / h);
    return {r.x + (r.w - w * k) / 2, r.y + (r.h - h * k) / 2, w * k, h * k};
}

struct Compositor {
    EGLConfig config = nullptr;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surfaces[2] = {EGL_NO_SURFACE, EGL_NO_SURFACE}, idle = EGL_NO_SURFACE;
    GLuint program = 0;
    GLint uDst, uSrc, uSwap, uEdge;
    int ticks = 0;
    PFNGLEGLIMAGETARGETTEXTURE2DOESPROC imageTarget = nullptr;

    bool init() {
        const EGLint want[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT | EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                               EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
        EGLint n = 0;
        if (!eglChooseConfig(display(), want, &config, 1, &n) || n < 1) return false;
        const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        context = eglCreateContext(display(), config, EGL_NO_CONTEXT, ca);
        const EGLint pa[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
        idle = eglCreatePbufferSurface(display(), config, pa);
        if (context == EGL_NO_CONTEXT || !eglMakeCurrent(display(), idle, idle, context)) return false;
        imageTarget = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)eglGetProcAddress("glEGLImageTargetTexture2DOES");
        const char *vs = "#version 300 es\nuniform vec4 d,s;out vec2 t;void main(){"
            "vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);t=s.xy+p*s.zw;gl_Position=vec4(d.xy+p*d.zw,0.,1.);}";
        const char *fs = "#version 300 es\nprecision mediump float;in highp vec2 t;uniform sampler2D x;uniform int swap;uniform highp vec4 edge;"
            "out vec4 o;void main(){vec4 c=texture(x,clamp(t,edge.xy,edge.zw));o=vec4(swap!=0?c.bgr:c.rgb,1.);}";
        program = glCreateProgram();
        for (auto [type, text] : {std::pair{GL_VERTEX_SHADER, vs}, std::pair{GL_FRAGMENT_SHADER, fs}}) {
            GLuint s = glCreateShader(type);
            glShaderSource(s, 1, &text, nullptr);
            glCompileShader(s);
            glAttachShader(program, s);
        }
        glLinkProgram(program);
        GLint ok = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[512] = "";
            glGetProgramInfoLog(program, sizeof log, nullptr, log);
            LOG("compositor: %s, %s", (const char *)glGetString(GL_VERSION), log);
        }
        uDst = glGetUniformLocation(program, "d");
        uSrc = glGetUniformLocation(program, "s");
        uSwap = glGetUniformLocation(program, "swap");
        uEdge = glGetUniformLocation(program, "edge");
        return ok;
    }
    void forget(Fb &f) {
        if (f.tex) glDeleteTextures(1, &f.tex);
        if (f.image != EGL_NO_IMAGE_KHR) eglDestroyImageKHR(display(), f.image);
        if (f.sync != EGL_NO_SYNC_KHR) eglDestroySyncKHR(display(), f.sync);
        f.tex = 0; f.image = EGL_NO_IMAGE_KHR; f.sync = EGL_NO_SYNC_KHR;
    }
    // Menus write into memory that is already on screen. Returns true when the texture has changed.
    bool refreshDumb(Fb &f) {
        const auto &d = *f.dumb;
        const size_t bytes = size_t(d.pitch) * f.h;
        const bool fresh = !f.tex;
        if (!fresh && f.copy.size() == bytes && !memcmp(f.copy.data(), d.px, bytes)) return false;
        f.copy.assign(d.px, d.px + bytes);
        if (fresh) glGenTextures(1, &f.tex);
        glBindTexture(GL_TEXTURE_2D, f.tex);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, d.pitch / 4);
        if (fresh) {
            params();
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, f.w, f.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, f.copy.data());
        } else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, f.w, f.h, GL_RGBA, GL_UNSIGNED_BYTE, f.copy.data());
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        return true;
    }
    static void params() {
        for (auto [k, v] : {std::pair{GL_TEXTURE_MIN_FILTER, GL_LINEAR}, std::pair{GL_TEXTURE_MAG_FILTER, GL_LINEAR},
                            std::pair{GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE}, std::pair{GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE}})
            glTexParameteri(GL_TEXTURE_2D, k, v);
    }
    void bind(Fb &f) {
        if (!f.gpu()) { glBindTexture(GL_TEXTURE_2D, f.tex); return; }
        if (f.fence >= 0) {
            const EGLint a[] = {EGL_SYNC_NATIVE_FENCE_FD_ANDROID, f.fence, EGL_NONE};
            EGLSyncKHR s = eglCreateSyncKHR(display(), EGL_SYNC_NATIVE_FENCE_ANDROID, a);
            if (s != EGL_NO_SYNC_KHR) { // it has taken the descriptor
                eglWaitSyncKHR(display(), s, 0);
                eglDestroySyncKHR(display(), s);
            } else {
                pollfd p{f.fence, POLLIN, 0};
                poll(&p, 1, 1000);
                close(f.fence);
            }
            f.fence = -1;
        }
        if (f.sync != EGL_NO_SYNC_KHR) eglWaitSyncKHR(display(), f.sync, 0);
        if (!f.tex) {
            const EGLint a[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
            f.image = eglCreateImageKHR(display(), EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID,
                                        eglGetNativeClientBufferANDROID(f.gpu()), a);
            glGenTextures(1, &f.tex);
            glBindTexture(GL_TEXTURE_2D, f.tex);
            params();
            imageTarget(GL_TEXTURE_2D, f.image);
        } else glBindTexture(GL_TEXTURE_2D, f.tex);
    }
    // mx is held.
    void draw(int out) {
        ANativeWindow *window = windows[out];
        int W = ANativeWindow_getWidth(window), H = ANativeWindow_getHeight(window);
        glDisable(GL_SCISSOR_TEST);
        glViewport(0, 0, W, H);
        glClearColor(0.07f, 0.07f, 0.082f, 1); // the dark theme's background
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(program);
        const bool page = pageShown;
        glEnable(GL_SCISSOR_TEST);
        for (int i = 0; i < (page ? 2 : 4); i++) {
            const auto &p = planes[i % 2];
            const int panel = p.crtc == CRTC ? 0 : 1;
            if (i > 1 && panel != layout.which) continue;
            if (outputOf(panel, page) != out) continue;
            const kms_rect &r = i > 1 ? layout.second : page ? layout.page[panel] : layout.game[panel];
            auto it = fbs.find(p.fb);
            if (r.w <= 0 || r.h <= 0 || it == fbs.end()) continue;
            Fb &f = *it->second;
            const auto v = [&](Prop k) { return double(p.v[k - 100]); };
            // The part of the window that this panel covers is black where no plane is.
            glScissor(r.x, H - r.y - r.h, r.w, r.h);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            const auto [x, y, w, h] = page ? inPanel(p, r) : fitted(p, r);
            double sx = v(P_SX) / 65536 / f.w, sy = v(P_SY) / 65536 / f.h, sw = v(P_SW) / 65536 / f.w, sh = v(P_SH) / 65536 / f.h;
            if (p.v[P_ROT - 100] & REFLECT_Y) { sy += sh; sh = -sh; }
            bind(f);
            // Filtering must not reach the other screen, which is next to this one in the same buffer.
            const double hx = .5 / f.w, hy = .5 / f.h;
            glUniform4f(uEdge, float(std::min(sx, sx + sw) + hx), float(std::min(sy, sy + sh) + hy),
                        float(std::max(sx, sx + sw) - hx), float(std::max(sy, sy + sh) - hy));
            glUniform1i(uSwap, !f.gpu());
            glUniform4f(uDst, float(2 * x / W - 1), float(1 - 2 * y / H), float(2 * w / W), float(-2 * h / H));
            glUniform4f(uSrc, float(sx), float(sy), float(sw), float(sh));
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        }
    }
    void tick(int64_t ns) {
        std::unique_lock lock(mx);
        for (auto &f : retired) forget(*f);
        retired.clear();
        bool changed = false;
        for (int i = 0; i < 2; i++) {
            if (!windowChanged[i]) continue;
            auto &surface = surfaces[i];
            if (surface != EGL_NO_SURFACE) {
                eglMakeCurrent(display(), idle, idle, context);
                eglDestroySurface(display(), surface);
                surface = EGL_NO_SURFACE;
            }
            if (windows[i]) {
                surface = eglCreateWindowSurface(display(), config, windows[i], nullptr);
                if (surface != EGL_NO_SURFACE) {
                    eglMakeCurrent(display(), surface, surface, context);
                    if (i) eglSwapInterval(display(), 0); // one of the two waits is enough
                    // Even steps are better than uneven ones, if the display can also have 60 Hz.
                    static const auto rate = reinterpret_cast<int32_t (*)(ANativeWindow *, float, int8_t)>(
                        dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate")); // Android 11
                    if (rate && panelStep(1e9 / displayHz) == 1e9 / 60) rate(windows[i], 60, 0);
                } else LOG("window surface %d 0x%x", i, eglGetError());
            }
            LOG("window %d: %dx%d", i, windows[i] ? ANativeWindow_getWidth(windows[i]) : 0, windows[i] ? ANativeWindow_getHeight(windows[i]) : 0);
            windowChanged[i] = false;
            dirty = changed = true;
        }
        if (changed) cv.notify_all();
        ++ticks;
        const bool page = [&] {
            for (auto &p : planes) {
                auto it = fbs.find(p.fb);
                if (p.crtc == CRTC + 1 && it != fbs.end() && !it->second->gpu()) return true;
            }
            return false;
        }();
        if (page != pageShown) { pageShown = page; dirty = true; page_shown(page); }
        const bool any = surfaces[0] != EGL_NO_SURFACE || surfaces[1] != EGL_NO_SURFACE;
        if (any && (dirty || (rescan && ticks % 2 == 0))) {
            for (auto &p : planes) {
                auto it = fbs.find(p.fb);
                if (it != fbs.end() && !it->second->gpu() && refreshDumb(*it->second)) dirty = true;
            }
        }
        if (dirty && any && haveLayout) {
            EGLSurface drawn[2] = {EGL_NO_SURFACE, EGL_NO_SURFACE};
            for (int i = 0; i < 2; i++) {
                if (surfaces[i] == EGL_NO_SURFACE) continue;
                if (!eglMakeCurrent(display(), surfaces[i], surfaces[i], context)) { LOG("window %d: EGL 0x%x", i, eglGetError()); continue; }
                draw(i);
                glFlush();
                drawn[i] = surfaces[i];
            }
            dirty = false;
            const uint64_t shown = committed;
            // The buffers on screen stay valid: only the program that waits for this flip frees them.
            lock.unlock();
            for (int i = 1; i >= 0; i--) {
                if (drawn[i] == EGL_NO_SURFACE) continue;
                eglMakeCurrent(display(), drawn[i], drawn[i], context);
                if (!eglSwapBuffers(display(), drawn[i])) LOG("window %d swap: EGL 0x%x", i, eglGetError());
            }
            lock.lock();
            composed = shown;
        } else if (!any) composed = committed;
        ++sequence;
        if (flipWanted && composed == committed) {
            flipWanted = false;
            for (uint32_t i = 0; i < 2; i++) {
                drm_event_vblank e{};
                e.base.type = DRM_EVENT_FLIP_COMPLETE;
                e.base.length = sizeof e;
                e.sequence = sequence;
                e.tv_sec = uint32_t(ns / 1000000000);
                e.tv_usec = uint32_t(ns % 1000000000 / 1000);
                e.crtc_id = CRTC + i;
                if (send(events[1], &e, sizeof e, MSG_DONTWAIT) < 0) LOG("flip event: %s", strerror(errno));
            }
        }
        cv.notify_all();
    }
    // The panels have about 60 Hz, whatever the display has, and it may change while a game runs. Of a
    // display with nearly a multiple of 60 Hz every second or third refresh counts, which is the smoothest.
    // For the others (90 or 144 Hz) it is the refresh next to each sixtieth of a second.
    double interval = 0, next = 0;
    int64_t last = 0;
    int odd = 0;
    bool due(int64_t ns) {
        const double passed = double(ns - last);
        last = ns;
        if (!interval) interval = 1e9 / displayHz;
        if (passed <= 0 || passed > 1e9) next = 0;
        else if (std::abs(passed / interval - 1) < .1) { interval += (passed - interval) * .05; odd = 0; }
        else if (passed < 4e7 && ++odd > 8) { interval = passed; odd = 0; } // more than a few late callbacks
        const double wanted = 1e9 / 60, step = panelStep(interval);
        if (ns < next - interval / 2) return false;
        next = step != wanted || next < double(ns) - wanted || next > double(ns) + wanted ? double(ns) + step : next + step;
        return true;
    }
    bool asked = false; // the display has been asked for its next refresh
    static void frame(long ns, void *self) { // long has 64 bits here
        auto &c = *static_cast<Compositor *>(self);
        c.asked = false;
        if (c.due(ns)) c.tick(ns);
    }
    // In the background there is no window to draw on. What Peel still animates there would only cost battery.
    int64_t gone = 0; // since when
    bool away(int64_t ns) {
        std::lock_guard l(mx);
        if (windows[0] || windows[1] || windowChanged[0] || windowChanged[1]) gone = 0;
        else if (!gone) gone = ns;
        return gone && ns - gone > 3000000000; // a window that turns is back before
    }
    void loop() {
        for (;;) {
            timespec t{};
            clock_gettime(CLOCK_MONOTONIC, &t);
            const int64_t ns = t.tv_sec * 1000000000ll + t.tv_nsec;
            const bool slow = away(ns);
            if (!slow && !asked) { asked = true; AChoreographer_postFrameCallback(AChoreographer_getInstance(), frame, this); }
            // Whoever waits for a flip goes on, four times a second. A new window wakes this up.
            if (ALooper_pollOnce(slow ? 250 : -1, nullptr, nullptr, nullptr) == ALOOPER_POLL_TIMEOUT) tick(ns + 250000000);
        }
    }
};

void run() {
    prctl(PR_SET_NAME, "peel:compose");
    static Compositor c;
    looper = ALooper_prepare(0);
    if (!c.init()) { looper = nullptr; LOG("compositor: EGL 0x%x", eglGetError()); return; }
    c.loop();
}
template <class T> T *make() { return static_cast<T *>(calloc(1, sizeof(T))); }
uint32_t *ids(std::initializer_list<uint32_t> v) {
    auto *p = static_cast<uint32_t *>(calloc(v.size() + 1, 4));
    std::copy(v.begin(), v.end(), p);
    return p;
}
} // namespace

struct _drmModeAtomicReq { struct Set { uint32_t object, property; uint64_t value; }; std::vector<Set> v; };

extern "C" {
void kms_setup(int w, int h, double hz) {
    std::lock_guard l(mx);
    panelW = w; panelH = h;
    displayHz = hz < 30 ? 60 : hz;
    refresh = 1e9 / panelStep(1e9 / displayHz);
}
void kms_window(int which, ANativeWindow *w) {
    std::unique_lock l(mx);
    if (windows[which]) ANativeWindow_release(windows[which]);
    windows[which] = w;
    if (w) ANativeWindow_acquire(w);
    windowChanged[which] = true;
    if (looper) ALooper_wake(looper);
    if (started) cv.wait_for(l, std::chrono::seconds(1), [&] { return !windowChanged[which]; });
}
void kms_set_layout(const kms_layout *l) { std::lock_guard g(mx); layout = *l; haveLayout = true; dirty = true; }
void kms_static_pages(void) { std::lock_guard l(mx); rescan = false; }
int kms_touch(int window, int begin, double x, double y, float *px, float *py) {
    std::lock_guard l(mx);
    static bool second; // the picture the touch began on
    const Plane &p = planes[planes[0].crtc == CRTC ? 1 : 0];
    for (int i = 0; i < 2; i++) {
        if (outputOf(1, pageShown) != window) return 0;
        if (!begin && i != int(second)) continue;
        if (i && (pageShown || layout.which != 1)) continue;
        const kms_rect r = i ? layout.second : pageShown ? layout.page[1] : layout.game[1];
        if (r.w <= 0 || r.h <= 0) continue;
        const Box b = pageShown ? Box{double(r.x), double(r.y), double(r.w), double(r.h)} : fitted(p, r);
        if (b.w <= 0) continue;
        const double u = (x - b.x) / b.w, v = (y - b.y) / b.h;
        if (begin && (u < 0 || u > 1 || v < 0 || v > 1)) continue;
        second = i;
        if (pageShown) { *px = float(u); *py = float(v); }
        else {
            *px = float((int32_t(p.v[P_X - 100]) + u * double(p.v[P_W - 100])) / panelW);
            *py = float((int32_t(p.v[P_Y - 100]) + v * double(p.v[P_H - 100])) / panelH);
        }
        return 1;
    }
    return 0;
}
int kms_touch_upper(int window, double x, double y, float *px, float *py) {
    std::lock_guard l(mx);
    const kms_rect &r = layout.page[0];
    if (!pageShown || outputOf(0, true) != window || r.w <= 0 || r.h <= 0) return 0;
    *px = float((x - r.x) / r.w); *py = float((y - r.y) / r.h);
    return *px >= 0 && *px <= 1 && *py >= 0 && *py <= 1;
}
int kms_upper(int *w, int *h) {
    std::lock_guard l(mx);
    upperSize(*w, *h);
    return layout.touch;
}
uint32_t kms_primary(uint32_t crtc) { return PLANE + (crtc - CRTC); }
int kms_open(void) {
    std::lock_guard l(mx);
    if (events[0] < 0 && socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, events)) return -1;
    if (!started) { started = true; compositor = std::thread(run); compositor.detach(); }
    return events[0];
}
void kms_fence(uint32_t id) {
    EGLSyncKHR s = eglCreateSyncKHR(display(), EGL_SYNC_FENCE_KHR, nullptr);
    glFlush();
    std::lock_guard l(mx);
    auto it = fbs.find(id);
    if (it == fbs.end()) { if (s != EGL_NO_SYNC_KHR) eglDestroySyncKHR(display(), s); return; }
    std::swap(it->second->sync, s);
    if (s != EGL_NO_SYNC_KHR) eglDestroySyncKHR(display(), s);
}
void *kms_mmap(void *a, size_t n, int prot, int flags, int fd, off_t offset) {
    if (fd < 0 || fd != events[0]) return mmap(a, n, prot, flags, fd, offset);
    std::lock_guard l(mx);
    auto it = dumbs.find(uint32_t(offset >> 12));
    if (it == dumbs.end()) { errno = EINVAL; return MAP_FAILED; }
    mapped.push_back(it->second);
    return it->second->px;
}
int kms_munmap(void *p, size_t n) {
    {
        std::lock_guard l(mx);
        for (auto it = mapped.begin(); it != mapped.end(); ++it) if ((*it)->px == p) { mapped.erase(it); return 0; }
    }
    return munmap(p, n);
}

int drmSetMaster(int) { return 0; }
int drmDropMaster(int) { return 0; }
int drmSetClientCap(int, uint64_t, uint64_t) { return 0; }
// Only the Vulkan path shares its buffers. The descriptor is no more than a name for the hardware buffer.
int drmPrimeHandleToFD(int, uint32_t handle, uint32_t, int *out) {
    std::lock_guard l(mx);
    auto it = dumbs.find(handle);
    if (it == dumbs.end()) { errno = ENOENT; return -1; }
    Dumb &d = *it->second;
    AHardwareBuffer_Desc a{};
    a.width = d.w; a.height = d.h; a.layers = 1;
    a.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
    a.usage = AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE | AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN;
    if (!d.ahb && AHardwareBuffer_allocate(&a, &d.ahb)) { d.ahb = nullptr; errno = ENOMEM; return -1; }
    *out = d.fd = open("/dev/null", O_RDWR | O_CLOEXEC);
    return d.fd < 0 ? -1 : 0;
}
__attribute__((visibility("default"))) AHardwareBuffer *peel_ahb_from_fd_v1(int fd) {
    std::lock_guard l(mx);
    for (auto it = dumbs.rbegin(); it != dumbs.rend(); ++it) if (it->second->fd == fd) return it->second->ahb;
    return nullptr;
}
int kms_dma_sync(int fd, const struct dma_buf_sync *s) {
    std::shared_ptr<Dumb> d;
    {
        std::lock_guard l(mx);
        for (auto it = dumbs.rbegin(); it != dumbs.rend() && !d; ++it) if (it->second->fd == fd) d = it->second;
    }
    if (!d || !d->ahb) { errno = ENOTTY; return -1; }
    if (s->flags & DMA_BUF_SYNC_END || !(s->flags & DMA_BUF_SYNC_READ)) return 0;
    AHardwareBuffer_Desc a{};
    AHardwareBuffer_describe(d->ahb, &a);
    void *from = nullptr;
    if (AHardwareBuffer_lock(d->ahb, AHARDWAREBUFFER_USAGE_CPU_READ_OFTEN, -1, nullptr, &from)) { errno = EIO; return -1; }
    for (uint32_t y = 0; y < d->h; y++)
        memcpy(d->px + size_t(y) * d->pitch, static_cast<uint8_t *>(from) + size_t(y) * a.stride * 4, d->pitch);
    AHardwareBuffer_unlock(d->ahb, nullptr);
    return 0;
}
int drmIoctl(int, unsigned long request, void *arg) {
    std::lock_guard l(mx);
    if (request == DRM_IOCTL_MODE_CREATE_DUMB) {
        auto &c = *static_cast<drm_mode_create_dumb *>(arg);
        auto d = std::make_shared<Dumb>();
        d->w = c.width; d->h = c.height; d->pitch = c.width * 4;
        d->size = (size_t(d->pitch) * d->h + 4095) & ~size_t(4095);
        void *p = mmap(nullptr, d->size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED) return -1;
        d->px = static_cast<uint8_t *>(p);
        c.handle = ++nextId; c.pitch = d->pitch; c.size = d->size;
        dumbs[c.handle] = d;
        return 0;
    }
    if (request == DRM_IOCTL_MODE_MAP_DUMB) {
        auto &m = *static_cast<drm_mode_map_dumb *>(arg);
        m.offset = uint64_t(m.handle) << 12;
        return dumbs.count(m.handle) ? 0 : (errno = ENOENT, -1);
    }
    if (request == DRM_IOCTL_MODE_DESTROY_DUMB) { dumbs.erase(static_cast<drm_mode_destroy_dumb *>(arg)->handle); return 0; }
    errno = EINVAL;
    return -1;
}
int drmHandleEvent(int fd, drmEventContext *c) {
    drm_event_vblank e;
    while (recv(fd, &e, sizeof e, MSG_DONTWAIT) == ssize_t(sizeof e)) {
        if (c->page_flip_handler2) c->page_flip_handler2(fd, e.sequence, e.tv_sec, e.tv_usec, e.crtc_id, nullptr);
        else if (c->page_flip_handler) c->page_flip_handler(fd, e.sequence, e.tv_sec, e.tv_usec, nullptr);
    }
    return 0;
}
int drmModeAddFB2(int, uint32_t w, uint32_t h, uint32_t, const uint32_t handles[4], const uint32_t *, const uint32_t *,
                  uint32_t *out, uint32_t) {
    std::lock_guard l(mx);
    auto f = std::make_shared<Fb>();
    f->w = w; f->h = h;
    if (auto d = dumbs.find(handles[0]); d != dumbs.end()) f->dumb = d->second;
    else if (auto b = bos.find(handles[0]); b != bos.end()) { f->ahb = b->second->ahb; AHardwareBuffer_acquire(f->ahb); }
    else { errno = ENOENT; return -ENOENT; }
    fbs[*out = ++nextId] = f;
    return 0;
}
int drmModeRmFB(int, uint32_t id) {
    std::lock_guard l(mx);
    auto it = fbs.find(id);
    if (it == fbs.end()) return -ENOENT;
    retired.push_back(it->second);
    fbs.erase(it);
    for (auto &p : planes) if (p.fb == id) { p.fb = 0; dirty = true; }
    return 0;
}

drmModeRes *drmModeGetResources(int) {
    auto *r = make<drmModeRes>();
    r->count_crtcs = r->count_connectors = r->count_encoders = 2;
    r->crtcs = ids({CRTC, CRTC + 1}); r->connectors = ids({CONN, CONN + 1}); r->encoders = ids({ENC, ENC + 1});
    return r;
}
void drmModeFreeResources(drmModeRes *r) { if (r) { free(r->crtcs); free(r->connectors); free(r->encoders); free(r); } }
drmModeConnector *drmModeGetConnector(int, uint32_t id) {
    if (id != CONN && id != CONN + 1) return nullptr;
    auto *c = make<drmModeConnector>();
    c->connector_id = id;
    c->connector_type = DRM_MODE_CONNECTOR_DSI;
    c->connector_type_id = id == CONN ? 2 : 1; // DSI-2 is the upper panel, as on RG DS
    c->connection = DRM_MODE_CONNECTED;
    c->count_encoders = 1; c->encoders = ids({ENC + (id - CONN)});
    c->count_modes = 1; c->modes = make<drmModeModeInfo>();
    std::lock_guard l(mx);
    auto &m = *c->modes;
    m.hdisplay = panelW; m.vdisplay = panelH;
    m.htotal = panelW + 100; m.vtotal = panelH + 50;
    m.clock = uint32_t(refresh * m.htotal * m.vtotal / 1000 + .5);
    m.vrefresh = uint32_t(refresh + .5);
    m.type = DRM_MODE_TYPE_PREFERRED;
    strcpy(m.name, "panel");
    return c;
}
void drmModeFreeConnector(drmModeConnector *c) { if (c) { free(c->encoders); free(c->modes); free(c); } }
const char *drmModeGetConnectorTypeName(uint32_t) { return "DSI"; }
drmModeEncoder *drmModeGetEncoder(int, uint32_t id) {
    auto *e = make<drmModeEncoder>();
    e->encoder_id = id; e->crtc_id = CRTC + (id - ENC); e->possible_crtcs = 1u << (id - ENC);
    return e;
}
void drmModeFreeEncoder(drmModeEncoder *e) { free(e); }
drmModePlaneRes *drmModeGetPlaneResources(int) {
    auto *r = make<drmModePlaneRes>();
    r->count_planes = 2; r->planes = ids({PLANE, PLANE + 1});
    return r;
}
void drmModeFreePlaneResources(drmModePlaneRes *r) { if (r) { free(r->planes); free(r); } }
drmModePlane *drmModeGetPlane(int, uint32_t id) {
    if (id != PLANE && id != PLANE + 1) return nullptr;
    auto *p = make<drmModePlane>();
    p->plane_id = id; p->possible_crtcs = 1u << (id - PLANE);
    p->count_formats = 1; p->formats = ids({DRM_FORMAT_XRGB8888});
    std::lock_guard l(mx);
    p->crtc_id = planes[id - PLANE].crtc; p->fb_id = planes[id - PLANE].fb;
    return p;
}
void drmModeFreePlane(drmModePlane *p) { if (p) { free(p->formats); free(p); } }
drmModeObjectProperties *drmModeObjectGetProperties(int, uint32_t id, uint32_t type) {
    auto *r = make<drmModeObjectProperties>();
    uint32_t first = P_FB, last = P_TYPE;
    if (type == DRM_MODE_OBJECT_CRTC) { first = P_MODE; last = P_ACTIVE; }
    if (type == DRM_MODE_OBJECT_CONNECTOR) first = last = P_CRTC;
    r->count_props = last - first + 1;
    r->props = static_cast<uint32_t *>(calloc(r->count_props, 4));
    r->prop_values = static_cast<uint64_t *>(calloc(r->count_props, 8));
    std::lock_guard l(mx);
    for (uint32_t i = 0; i < r->count_props; i++) {
        r->props[i] = first + i;
        if (type == DRM_MODE_OBJECT_PLANE && (id == PLANE || id == PLANE + 1))
            r->prop_values[i] = first + i == P_TYPE ? DRM_PLANE_TYPE_PRIMARY : planes[id - PLANE].v[first + i - 100];
    }
    return r;
}
void drmModeFreeObjectProperties(drmModeObjectProperties *p) { if (p) { free(p->props); free(p->prop_values); free(p); } }
drmModePropertyRes *drmModeGetProperty(int, uint32_t id) {
    if (id < P_FB || id >= P_END) return nullptr;
    auto *p = make<drmModePropertyRes>();
    p->prop_id = id;
    snprintf(p->name, sizeof p->name, "%s", propName[id - 100]);
    if (id == P_ROT) {
        p->count_enums = 2;
        p->enums = static_cast<drm_mode_property_enum *>(calloc(2, sizeof *p->enums));
        p->enums[0].value = 0; strcpy(p->enums[0].name, "rotate-0");
        p->enums[1].value = 5; strcpy(p->enums[1].name, "reflect-y");
    }
    return p;
}
void drmModeFreeProperty(drmModePropertyRes *p) { if (p) { free(p->enums); free(p); } }
int drmModeCreatePropertyBlob(int, const void *, size_t, uint32_t *id) { std::lock_guard l(mx); *id = ++nextId; return 0; }

drmModeAtomicReq *drmModeAtomicAlloc(void) { return new _drmModeAtomicReq; }
drmModeAtomicReq *drmModeAtomicDuplicate(const drmModeAtomicReq *r) { return new _drmModeAtomicReq(*r); }
void drmModeAtomicFree(drmModeAtomicReq *r) { delete r; }
int drmModeAtomicAddProperty(drmModeAtomicReq *r, uint32_t o, uint32_t p, uint64_t v) {
    if (p < P_FB || p >= P_END) return -EINVAL;
    r->v.push_back({o, p, v});
    return int(r->v.size());
}
void kms_page(drmModeAtomicReq *r, int panel, uint32_t fb, int w, int h) {
    const uint32_t o = PLANE + panel;
    const uint64_t W = uint64_t(w) << 16, H = uint64_t(h) << 16;
    const std::pair<Prop, uint64_t> all[] = {{P_FB, fb}, {P_CRTC, CRTC + panel}, {P_SX, 0}, {P_SY, 0}, {P_SW, W}, {P_SH, H},
                                             {P_X, 0}, {P_Y, 0}, {P_W, w}, {P_H, h}, {P_ROT, 1}};
    for (auto [k, v] : all) r->v.push_back({o, k, v});
}
int drmModeAtomicCommit(int, const drmModeAtomicReq *r, uint32_t flags, void *) {
    std::unique_lock l(mx);
    Plane next[2] = {planes[0], planes[1]};
    for (const auto &s : r->v) {
        if (s.object != PLANE && s.object != PLANE + 1) continue; // panels are always on
        auto &p = next[s.object - PLANE];
        if (s.property == P_FB) {
            if (s.value && !fbs.count(uint32_t(s.value))) return -(errno = ENOENT);
            p.fb = uint32_t(s.value);
        }
        if (s.property == P_CRTC) p.crtc = uint32_t(s.value);
        p.v[s.property - 100] = s.value;
    }
    if (flags & DRM_MODE_ATOMIC_TEST_ONLY) return 0;
    if (flags & DRM_MODE_ATOMIC_NONBLOCK && flipWanted) return -(errno = EBUSY);
    std::shared_ptr<Fb> fenced;
    for (const auto &s : r->v) {
        if (s.property != P_FENCE || (s.object != PLANE && s.object != PLANE + 1) || int(s.value) < 0) continue;
        auto it = fbs.find(next[s.object - PLANE].fb);
        if (it == fbs.end() || it->second == fenced) continue; // both panels show one buffer
        fenced = it->second;
        driver_picture();
        if (fenced->fence >= 0) close(fenced->fence);
        fenced->fence = fcntl(int(s.value), F_DUPFD_CLOEXEC, 0);
    }
    planes[0] = next[0]; planes[1] = next[1];
    dirty = true;
    const uint64_t mine = ++committed;
    if (flags & DRM_MODE_PAGE_FLIP_EVENT) flipWanted = true;
    else cv.wait_for(l, std::chrono::milliseconds(100), [&] { return composed >= mine; });
    return 0;
}

// GBM and the EGL entry points that differ from Mesa. The frontend finds them by name in this library.
#define EXPORT __attribute__((visibility("default")))
union gbm_handle { void *ptr; uint64_t u64; };
EXPORT void *gbm_create_device(int) { return &panelW; }
EXPORT gbm_bo *gbm_bo_create(void *, uint32_t w, uint32_t h, uint32_t, uint32_t) {
    AHardwareBuffer_Desc d{};
    d.width = w; d.height = h; d.layers = 1;
    d.format = AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM;
    d.usage = AHARDWAREBUFFER_USAGE_GPU_FRAMEBUFFER | AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE;
    auto *b = new gbm_bo{nullptr, 0, int(w), int(h)};
    if (AHardwareBuffer_allocate(&d, &b->ahb)) { delete b; return nullptr; }
    std::lock_guard l(mx);
    bos[b->handle = ++nextId] = b;
    return b;
}
EXPORT void gbm_bo_destroy(gbm_bo *b) {
    if (!b) return;
    { std::lock_guard l(mx); bos.erase(b->handle); }
    AHardwareBuffer_release(b->ahb);
    delete b;
}
EXPORT gbm_handle gbm_bo_get_handle(gbm_bo *b) { gbm_handle h; h.u64 = b->handle; return h; }
EXPORT uint32_t gbm_bo_get_stride(gbm_bo *b) { return b->w * 4; }
EXPORT uint64_t gbm_bo_get_modifier(gbm_bo *) { return 0; }

static EGLImageKHR pixmapImage(EGLDisplay d, EGLContext c, EGLenum target, EGLClientBuffer buffer, const EGLint *a) {
    if (target != EGL_NATIVE_PIXMAP_KHR) return eglCreateImageKHR(d, c, target, buffer, a);
    const EGLint keep[] = {EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    return eglCreateImageKHR(d, EGL_NO_CONTEXT, EGL_NATIVE_BUFFER_ANDROID,
                             eglGetNativeClientBufferANDROID(reinterpret_cast<gbm_bo *>(buffer)->ahb), keep);
}
EXPORT void *peel_egl_symbol(const char *name) {
    if (!strcmp(name, "eglCreateImageKHR")) return (void *)pixmapImage;
    return (void *)eglGetProcAddress(name);
}
EXPORT EGLDisplay peel_egl_display(unsigned, void *, const long *) { return display(); }
EXPORT EGLBoolean peel_egl_current(EGLDisplay d, EGLSurface draw, EGLSurface read, EGLContext c) {
    if (eglMakeCurrent(d, draw, read, c)) return EGL_TRUE;
    if (draw || !c) return EGL_FALSE;
    // A driver without surfaceless contexts. Nothing is drawn to the small surface.
    EGLint id = 0, n = 0;
    EGLConfig config;
    eglQueryContext(d, c, EGL_CONFIG_ID, &id);
    const EGLint same[] = {EGL_CONFIG_ID, id, EGL_NONE}, size[] = {EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE};
    if (!eglChooseConfig(d, same, &config, 1, &n) || n != 1) return EGL_FALSE;
    EGLSurface small = eglCreatePbufferSurface(d, config, size);
    return small != EGL_NO_SURFACE && eglMakeCurrent(d, small, small, c);
}
EXPORT EGLContext peel_egl_context(EGLDisplay d, EGLConfig c, EGLContext share, const EGLint *a) {
    if (!c) {
        // The core makes its worker contexts with this one's configuration. A real one suits more drivers than none.
        const EGLint want[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT | EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                               EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
        EGLint n = 0;
        eglChooseConfig(d, want, &c, 1, &n);
    }
    // 3.2 first: the core uses it where there is one.
    const EGLint high[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2, EGL_NONE};
    EGLContext x = eglCreateContext(d, c, share, high);
    return x != EGL_NO_CONTEXT ? x : eglCreateContext(d, c, share, a);
}
}
