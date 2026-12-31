// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstring>
#include "src-kms.h"
#include "kms.h"
#include "xf86drm.h"
#include "xf86drmMode.h"
#include "drm_fourcc.h"
namespace banana {
bool Display::make(Page &b, int width, int height) {
    drm_mode_create_dumb d{};
    d.width = width; d.height = height; d.bpp = 32;
    const uint32_t none[4] = {};
    drm_mode_map_dumb m{};
    if (drmIoctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &d)) return false;
    m.handle = b.handle = d.handle;
    const uint32_t handles[4] = {d.handle}, pitches[4] = {d.pitch};
    drmIoctl(fd, DRM_IOCTL_MODE_MAP_DUMB, &m);
    b.size = d.size;
    b.px = static_cast<uint8_t *>(kms_mmap(nullptr, d.size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, m.offset));
    drmModeAddFB2(fd, width, height, DRM_FORMAT_XRGB8888, handles, pitches, none, &b.fb, 0);
    b.missed = {0, 0, width, height};
    return true;
}
void Display::drop(Page &b) {
    if (!b.fb) return;
    drmModeRmFB(fd, b.fb);
    kms_munmap(b.px, b.size);
    drm_mode_destroy_dumb d{};
    d.handle = b.handle;
    drmIoctl(fd, DRM_IOCTL_MODE_DESTROY_DUMB, &d);
    b = {};
}
bool Display::upper(int width, int height) {
    if (width == topW && height == topH) return true;
    Page next[2];
    for (auto &b : next) if (!make(b, width, height)) { drop(next[0]); return false; }
    // One of the old pages is on screen until the next flip is done.
    for (int i = 0; i < 2; i++) { drop(old[i]); old[i] = page[0][i]; page[0][i] = next[i]; }
    topW = width; topH = height;
    return true;
}
bool Display::open(const std::string &, std::string &error) {
    fd = kms_open();
    drmModeConnector *c = fd < 0 ? nullptr : drmModeGetConnector(fd, 20);
    if (!c) { error = "No display"; return false; }
    w = c->modes[0].hdisplay; h = c->modes[0].vdisplay;
    drmModeFreeConnector(c);
    topW = w; topH = h;
    for (auto &screen : page) for (auto &b : screen) if (!make(b, w, h)) { error = "No memory for the display"; return false; }
    kms_static_pages();
    return true;
}
bool Display::present(const uint32_t *const screens[2], const Damage damage[2]) {
    const int back = 1 - front;
    auto *r = drmModeAtomicAlloc();
    for (int s = 0; s < 2; s++) {
        auto &b = page[s][back];
        const int W = s ? w : topW, H = s ? h : topH;
        for (auto &p : page[s]) p.missed.add(damage[s]);
        for (int y = b.missed.y0; y < b.missed.y1; y++)
            memcpy(b.px + (size_t(y) * W + b.missed.x0) * 4, screens[s] + size_t(y) * W + b.missed.x0,
                   size_t(b.missed.x1 - b.missed.x0) * 4);
        b.missed = {};
        kms_page(r, s, b.fb, W, H);
    }
    const int e = drmModeAtomicCommit(fd, r, DRM_MODE_ATOMIC_NONBLOCK | DRM_MODE_PAGE_FLIP_EVENT, nullptr);
    drmModeAtomicFree(r);
    if (e) return false;
    front = back;
    pending = 2;
    return true;
}
void Display::handleEvents() {
    static int *count;
    count = &pending;
    drmEventContext c{};
    c.version = 3;
    c.page_flip_handler2 = [](int, unsigned, unsigned, unsigned, unsigned, void *) { if (*count > 0) --*count; };
    drmHandleEvent(fd, &c);
    if (!pending && !page[0][front].missed.x1) for (auto &b : old) drop(b);
}
}
