// SPDX-License-Identifier: GPL-3.0-or-later
static int use_fixed_top(int w,int h,const char *override) {
    if (override && !strcmp(override,"1")) return 1;
    if (override && !strcmp(override,"0")) return 0;
    return w==640 && h==480;
}
static int panel_fit[NBUF];
static void border_prepare(void);
#include "panel-setup.h"

static int platform_hud_capacity(int w) { return margin_capacity(w); }
static void compose_top(int b);
static void platform_compose(int b) {
    if (fixed_top || fixed_low) compose_top(b);
}
