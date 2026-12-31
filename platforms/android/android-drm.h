// SPDX-License-Identifier: GPL-3.0-or-later
#define PEEL_TOP_CONNECTOR "DSI-2"
#include "host/kms.h"

static int platform_card(void) { return kms_open(); }
static int platform_panel(const drmModeConnector *c) { (void)c; return 1; }
static void platform_dimensions(void) {
    PW = scr[0].mode.hdisplay; PH = scr[0].mode.vdisplay;
}
static void platform_plane(drmModePlaneRes *pr, struct screen *s, int k) {
    if (pr && (uint32_t)k < pr->count_planes) s->plane = kms_primary(s->crtc);
}
