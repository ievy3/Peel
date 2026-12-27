// SPDX-License-Identifier: GPL-3.0-or-later
#define PEEL_TOP_CONNECTOR "DSI-2"

static int platform_card(void) { return open("/dev/dri/card0", O_RDWR | O_CLOEXEC); }
static int platform_panel(const drmModeConnector *c) { (void)c; return 1; }
static void platform_dimensions(void) {
    PW = scr[0].mode.hdisplay; PH = scr[0].mode.vdisplay;
}
static void platform_plane(drmModePlaneRes *pr, struct screen *s, int k) {
    (void)k;
    for (uint32_t i = 0; pr && i < pr->count_planes && !s->plane; i++) {
        drmModePlane *p = drmModeGetPlane(drm_fd, pr->planes[i]);
        if (!p) continue;
        if ((p->possible_crtcs & s->crtc_mask) && prop_val(p->plane_id, DRM_MODE_OBJECT_PLANE, "type") == DRM_PLANE_TYPE_PRIMARY) s->plane = p->plane_id;
        drmModeFreePlane(p);
    }
}
