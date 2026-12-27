// SPDX-License-Identifier: GPL-3.0-or-later
static void commit_fb(uint32_t fb) {
    drmModeAtomicReq *r = drmModeAtomicAlloc();
    for (int s = 0; s < 2; s++) {
        if (fixed_low && screens_swapped) {
            // Swapped RG DS: put the controls on the lower panel and leave the prepared copy above.
            drmModeAtomicAddProperty(r,scr[s].plane,scr[s].p_fb,s ? game_fb(b_front,1) : fb);
            if (s) game_rects(r,1,0);
            else plane_rects(r,&scr[0],1,0);
            continue;
        }
        // The classic menu draws controls on the lower screen. Keep the
        // prepared top image instead of scanning a core-sized buffer 1:1.
        drmModeAtomicAddProperty(r,scr[s].plane,scr[s].p_fb,
                                 fixed_top && !s ? game_fb(b_front,0) : fb);
        if (fixed_low && s) plane_rects(r,&scr[s],s,0);
        else game_rects(r,s,0);
    }
    int e = border_commit(r,0,0);
    if (e) say("메뉴 commit 실패: %s", strerror(-e));
    drmModeAtomicFree(r);
}
// The panel-sized menu buffer (PW x 2*PH, top panel above the bottom one) on both planes, unscaled and not flipped.
static int commit_menu_hires(uint32_t fb) {
    drmModeAtomicReq *r = drmModeAtomicAlloc();
    for (int s = 0; s < 2; s++) {
        struct screen *c = &scr[s^screens_swapped];              // the menu never swaps
        drmModeAtomicAddProperty(r, c->plane, c->p_fb, fb);
        native_panel(r,s);
    }
    int e = border_commit(r,0,0);
    if (e) say("menu (panel size) commit failed: %s", strerror(-e));
    drmModeAtomicFree(r);
    return e;
}
// Back to the game frame b with its own rectangles.
static void commit_game(int b) {
    drmModeAtomicReq *r = drmModeAtomicAlloc();
    int rows=frame_margin(b);
    for (int s = 0; s < 2; s++) { drmModeAtomicAddProperty(r, scr[s].plane, scr[s].p_fb, game_fb(b,s)); scanout_rects(r,b,s,rows); }
    int e = border_commit(r,0,1);
    if (e) { need_rects=1; say("game commit after menu failed: %s", strerror(-e)); }
    else {
        hud_shown=rows;
        fit_shown=fixed_top ? panel_fit[b] : fit_mode;
        need_rects=0;
    }
    drmModeAtomicFree(r);
}

static int keyboard_plane(void) {
    drmModeAtomicReq* r=drmModeAtomicAlloc();
    if(!r)return -1;
    int fb=drmModeAtomicAddProperty(r,scr[1^screens_swapped].plane,scr[1^screens_swapped].p_fb,m_fb);
    native_panel_at(r,1^screens_swapped,0);
    int err=fb<0?fb:drmModeAtomicCommit(drm_fd,r,0,NULL);
    drmModeAtomicFree(r);
    return err;
}

static int platform_menu_present(int hires,int shown,int cursor_only) {
    (void)cursor_only;
    if (shown) return 0;
    if (hires) return commit_menu_hires(m_fb);
    commit_fb(m_fb);
    return 0;
}
static void platform_resume(int src, int hires, int shown_once) {
    if ((fixed_top || fixed_low) && hires && shown_once && panel_fit[src]!=fit_mode) {
        compose_top(src);
        glFlush();
    }
}
static void platform_release(drmModeAtomicReq *r) {
    border_commit(r,0,0);
    drmModeAtomicFree(r);
    border_release();
}
