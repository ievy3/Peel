// SPDX-License-Identifier: GPL-3.0-or-later
// One gamepad and the panels' touchscreens as event devices. The app writes input_event records into
// FIFOs in PEEL_RUN/input. ioctl() on them answers what the kernel would.
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <mutex>
#include <string>
#include <linux/dma-buf.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "compat.h"
#include "input.h"
#include "xf86drm.h"
#include "../platform.h"

namespace {
constexpr int touchMax = 9999;
struct Device {
    const char *name;
    int fd = -1;
    ino_t inode = 0;
    unsigned long keys[KEY_MAX / 64 + 1] = {}, axes[ABS_MAX / 64 + 1] = {}, down[KEY_MAX / 64 + 1] = {};
    int value[ABS_MAX + 1] = {};
    void has(unsigned long *set, int bit) { set[bit / 64] |= 1ul << (bit % 64); }
} pad{PEEL_STICK_PAD}, touches[]{{"Peel upper panel"}, {"Peel lower panel"}};
std::mutex mx;

bool put(Device &d, const input_event *e, int n) {
    timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    input_event out[16];
    int k = 0;
    for (int i = 0; i < n; i++) out[k++] = e[i];
    out[k++] = {.type = EV_SYN, .code = SYN_REPORT, .value = 0};
    for (int i = 0; i < k; i++) { out[i].time.tv_sec = t.tv_sec; out[i].time.tv_usec = t.tv_nsec / 1000; }
    return ::write(d.fd, out, k * sizeof *out) == ssize_t(k * sizeof *out);
}
int touchId;
bool held(const Device &d, int code) { return d.down[code / 64] >> (code % 64) & 1; }
void write(Device &d, const input_event *e, int n) {
    if (put(d, e, n)) return;
    // Nobody reads while a game starts or is stopped, and now the queue is full. The state is all that
    // counts then: the reader asks for a gamepad's after SYN_DROPPED, a touch is told again.
    input_event old[64];
    while (::read(d.fd, old, sizeof old) > 0) {}
    const input_event dropped = {.type = EV_SYN, .code = SYN_DROPPED, .value = 0};
    put(d, &dropped, 1);
    if (&d == &pad) return;
    const bool on = held(d, BTN_TOUCH);
    const input_event now[] = {
        {.type = EV_ABS, .code = ABS_MT_SLOT, .value = 0},
        {.type = EV_ABS, .code = ABS_MT_POSITION_X, .value = d.value[ABS_X]},
        {.type = EV_ABS, .code = ABS_MT_POSITION_Y, .value = d.value[ABS_Y]},
        {.type = EV_ABS, .code = ABS_MT_TRACKING_ID, .value = on ? touchId & 0xffff : -1},
        {.type = EV_KEY, .code = BTN_TOUCH, .value = on}};
    put(d, now, 5);
}
bool make(Device &d, const std::string &dir, int number, const std::string &bus) {
    const auto node = dir + "/input/event" + std::to_string(number);
    const auto sys = dir + "/sysinput/event" + std::to_string(number);
    unlink(node.c_str());
    if (mkfifo(node.c_str(), 0600)) return false;
    mkdir(sys.c_str(), 0700);
    const auto real = dir + "/devices/" + bus;
    mkdir(real.c_str(), 0700);
    unlink((sys + "/device").c_str());
    if (symlink(real.c_str(), (sys + "/device").c_str())) return false;
    d.fd = open(node.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC); // read and write: never a hang-up for the reader
    struct stat s;
    if (d.fd < 0 || fstat(d.fd, &s)) return false;
    d.inode = s.st_ino;
    return true;
}
} // namespace

bool input_start(const char *run, bool library) {
    const std::string dir = run;
    for (const char *s : {"", "/input", "/sysinput", "/devices"}) mkdir((dir + s).c_str(), 0700);
    for (int c = BTN_SOUTH; c <= BTN_THUMBR; c++) pad.has(pad.keys, c);
    for (int c = BTN_DPAD_UP; c <= BTN_DPAD_RIGHT; c++) pad.has(pad.keys, c);
    for (int a : {ABS_X, ABS_Y, ABS_RX, ABS_RY, ABS_HAT0X, ABS_HAT0Y}) pad.has(pad.axes, a);
    for (auto &touch : touches) {
        touch.has(touch.keys, BTN_TOUCH);
        for (int a : {ABS_X, ABS_Y, ABS_MT_SLOT, ABS_MT_TRACKING_ID, ABS_MT_POSITION_X, ABS_MT_POSITION_Y}) touch.has(touch.axes, a);
    }
    if (library ? !make(touches[0], dir, 2, "upper") : unlink((dir + "/input/event2").c_str()) && errno != ENOENT) return false;
    return make(pad, dir, 0, "gamepad") && make(touches[1], dir, 1, PEEL_BOTTOM_BUS);
}
void input_key(int code, bool pressed) {
    if (code < 0 || code > KEY_MAX) return;
    std::lock_guard l(mx);
    const unsigned long bit = 1ul << (code % 64);
    if (!!(pad.down[code / 64] & bit) == pressed) return;
    pad.down[code / 64] ^= bit;
    input_event e = {.type = EV_KEY, .code = uint16_t(code), .value = pressed};
    write(pad, &e, 1);
}
void input_axes(int first, int x, int y) { // ABS_X, ABS_RX or ABS_HAT0X and the next axis
    std::lock_guard l(mx);
    input_event e[2];
    int n = 0;
    for (int i = 0; i < 2; i++) {
        const int v = i ? y : x;
        if (pad.value[first + i] == v) continue;
        pad.value[first + i] = v;
        e[n++] = {.type = EV_ABS, .code = uint16_t(first + i), .value = v};
    }
    if (n) write(pad, e, n);
}
void input_touch(int panel, bool pressed, float x, float y) { // 0..1 on the panel
    std::lock_guard l(mx);
    Device &touch = touches[panel];
    if (touch.fd < 0) return;
    const bool was = held(touch, BTN_TOUCH);
    if (!pressed && !was) return;
    input_event e[6];
    int n = 0;
    if (pressed) {
        const int px = int(std::clamp(x, 0.f, 1.f) * touchMax), py = int(std::clamp(y, 0.f, 1.f) * touchMax);
        touch.value[ABS_X] = px; touch.value[ABS_Y] = py;
        e[n++] = {.type = EV_ABS, .code = ABS_MT_SLOT, .value = 0};
        // The position comes first, so that nobody sees the new touch at the old place.
        e[n++] = {.type = EV_ABS, .code = ABS_MT_POSITION_X, .value = px};
        e[n++] = {.type = EV_ABS, .code = ABS_MT_POSITION_Y, .value = py};
        if (!was) e[n++] = {.type = EV_ABS, .code = ABS_MT_TRACKING_ID, .value = ++touchId & 0xffff};
    } else e[n++] = {.type = EV_ABS, .code = ABS_MT_TRACKING_ID, .value = -1};
    if (was != pressed) {
        touch.down[BTN_TOUCH / 64] ^= 1ul << (BTN_TOUCH % 64);
        e[n++] = {.type = EV_KEY, .code = BTN_TOUCH, .value = pressed};
    }
    write(touch, e, n);
}
void input_release() {
    for (int c = BTN_SOUTH; c <= BTN_DPAD_RIGHT; c++) input_key(c, false);
    input_axes(ABS_X, 0, 0); input_axes(ABS_RX, 0, 0); input_axes(ABS_HAT0X, 0, 0);
    for (int i = 0; i < 2; i++) input_touch(i, false, 0, 0);
}
bool input_upper() { return touches[0].fd >= 0; }
// An empty report. Whoever waits for input looks around once.
void input_wake() {
    std::lock_guard l(mx);
    if (touches[0].fd >= 0) put(touches[0], nullptr, 0);
}

extern "C" int peel_ioctl(int fd, unsigned long request, void *arg) {
    if (request == (unsigned long)DMA_BUF_IOCTL_SYNC) return kms_dma_sync(fd, static_cast<dma_buf_sync *>(arg));
    if (_IOC_TYPE(request) == 'd') return drmIoctl(fd, request, arg);
    if (_IOC_TYPE(request) != 'E') return (ioctl)(fd, request, arg);
    struct stat s;
    if (fstat(fd, &s)) return -1;
    Device *d = s.st_ino == pad.inode ? &pad : s.st_ino == touches[1].inode ? &touches[1] :
                touches[0].fd >= 0 && s.st_ino == touches[0].inode ? &touches[0] : nullptr;
    if (!d) { errno = ENOTTY; return -1; }
    const unsigned nr = _IOC_NR(request), size = _IOC_SIZE(request);
    std::lock_guard l(mx);
    const auto copy = [&](const void *from, size_t have) {
        memset(arg, 0, size);
        memcpy(arg, from, std::min<size_t>(have, size));
        return int(std::min<size_t>(have, size));
    };
    if (nr == _IOC_NR(EVIOCGNAME(0))) return copy(d->name, strlen(d->name) + 1);
    if (nr == _IOC_NR(EVIOCGKEY(0))) return copy(d->down, sizeof d->down);
    if (nr == _IOC_NR(EVIOCGBIT(EV_KEY, 0))) return copy(d->keys, sizeof d->keys);
    if (nr == _IOC_NR(EVIOCGBIT(EV_ABS, 0))) return copy(d->axes, sizeof d->axes);
    if (nr >= _IOC_NR(EVIOCGABS(0)) && nr <= _IOC_NR(EVIOCGABS(ABS_MAX)) && size == sizeof(input_absinfo)) {
        const int a = nr - _IOC_NR(EVIOCGABS(0));
        input_absinfo i{};
        i.value = d->value[a];
        if (d != &pad) i.maximum = touchMax;
        else if (a == ABS_HAT0X || a == ABS_HAT0Y) { i.minimum = -1; i.maximum = 1; }
        else { i.minimum = -32767; i.maximum = 32767; }
        *static_cast<input_absinfo *>(arg) = i;
        return 0;
    }
#ifdef EVIOCSMASK
    if (nr == _IOC_NR(EVIOCSMASK)) return 0;
#endif
    errno = EINVAL;
    return -1;
}
