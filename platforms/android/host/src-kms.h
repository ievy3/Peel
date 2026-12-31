// SPDX-License-Identifier: GPL-3.0-or-later
// stage.py installs this as src/kms.h: the display of the library on the virtual panels.
#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
namespace banana {
struct Damage {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0; // [x0, x1) x [y0, y1)
    bool empty() const { return x0 >= x1 || y0 >= y1; }
    void add(const Damage &o) {
        if (o.empty()) return;
        if (empty()) { *this = o; return; }
        x0 = std::min(x0, o.x0); y0 = std::min(y0, o.y0);
        x1 = std::max(x1, o.x1); y1 = std::max(y1, o.y1);
    }
};
class Display {
public:
    // Another size for the upper panel, before the next present().
    bool upper(int width, int height);
    bool open(const std::string &top, std::string &error);
    int width() const { return w; }
    int height() const { return h; }
    int pollFd() const { return fd; }
    bool flipPending() const { return pending > 0; }
    bool present(const uint32_t *const screens[2], const Damage damage[2]);
    void handleEvents();
    void restartPanels() {}

private:
    struct Page { uint32_t fb = 0, handle = 0; uint8_t *px = nullptr; size_t size = 0; Damage missed; } page[2][2], old[2];
    bool make(Page &p, int width, int height);
    void drop(Page &p);
    int fd = -1, w = 0, h = 0, topW = 0, topH = 0, pending = 0, front = 0;
};
}
