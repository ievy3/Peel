// SPDX-License-Identifier: GPL-3.0-or-later
static int touch_frame(double *fx, double *fy) {
    int sx, sy, sw, sh, dx, dy, dw, dh; screen_rect(1, &sx, &sy, &sw, &sh); panel_rect(1, &dx, &dy, &dw, &dh);
    double px = (double)(t_x - t_minx) / (t_maxx - t_minx) * (PW - 1), py = (double)(t_y - t_miny) / (t_maxy - t_miny) * (PH - 1);
    if (top_touch_active()) {
        px = (double)(top_touch.x - top_touch.minx) / (top_touch.maxx - top_touch.minx) * (PW - 1);
        py = (double)(top_touch.y - top_touch.miny) / (top_touch.maxy - top_touch.miny) * (PH - 1);
    }
    *fx = sx + (px - dx) / dw * sw; *fy = sy + (py - dy) / dh * sh;
    *fx = *fx < sx ? sx : *fx > sx + sw - 1 ? sx + sw - 1 : *fx; *fy = *fy < sy ? sy : *fy > sy + sh - 1 ? sy + sh - 1 : *fy;
    return 1;
}
