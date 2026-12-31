// SPDX-License-Identifier: GPL-3.0-or-later
// Android has no implicit fences between two GL contexts. Give the compositor one for each
// published frame, taken on the GL thread after all of the frame's commands.
#define platform_compose rgds_compose
#include "../rgds/rgds-panels.h"
#undef platform_compose
// A few numbers on a large picture: tell Adreno which part they are in, or it loads and stores all of it.
static void (*region_start)(unsigned,unsigned,unsigned,unsigned,unsigned), (*region_stop)(unsigned);
static void region_begin(int x,int y,int w,int h) {
    static int asked;
    if (!asked) {
        asked=1;
        const char *all=(const char *)glGetString(0x1F03);
        if (all && strstr(all,"GL_QCOM_tiled_rendering")) {
            region_start=(void (*)(unsigned,unsigned,unsigned,unsigned,unsigned))egl_gpa("glStartTilingQCOM");
            region_stop=(void (*)(unsigned))egl_gpa("glEndTilingQCOM");
        }
        say("Counter drawn in its own region: %s",region_start && region_stop?"yes":"no");
    }
    if (x<0) { w+=x; x=0; }
    if (x+w>FW) w=FW-x;
    if (region_start && region_stop) region_start(x,y,w,h,1);
}
static void region_end(void) { if (region_start && region_stop) region_stop(1); }
static void kms_fences(int b) {
    if (!vk_direct) {
        uint32_t fb[3]={bufs[b].fb, fixed_top?top_panel[b].fb:0, fixed_low?low_panel[b].fb:0};
        for (int i=0;i<3;i++) if (fb[i]) kms_fence(fb[i]);
    }
}
static void platform_compose(int b) {
    rgds_compose(b);
    kms_fences(b);
}
