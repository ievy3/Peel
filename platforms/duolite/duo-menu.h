// SPDX-License-Identifier: GPL-3.0-or-later
#include "duo-menu-scanout.h"
static void commit_fb(uint32_t fb) {
    (void)fb;
    platform_menu_present(0,0,0);
}
static void commit_game(int b) {
    platform_compose(b);
    if(!vk_direct)glFlush();
    if(duo_flip(b,0))say("Duo resume flip failed");
    else {fit_shown=fit_mode;need_rects=0;}
}

static int keyboard_plane(void) { return duo_pair(0,m_fb,0); }
static void platform_resume(int src,int hires,int shown_once) {
    // commit_game always recomposes the current frame.
    (void)src; (void)hires; (void)shown_once;
}
static void platform_release(drmModeAtomicReq *r) {
    drmModeAtomicCommit(drm_fd,r,0,NULL);
    drmModeAtomicFree(r);
    duo_release();
}
