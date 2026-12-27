// SPDX-License-Identifier: GPL-3.0-or-later
static int hud_margin(void) { return 0; }
static int present(int b) {
    double t=now();
    int rc=duo_flip(b,modeset_done?DRM_MODE_ATOMIC_NONBLOCK|DRM_MODE_PAGE_FLIP_EVENT:0);
    commit_cost+=now()-t;
    if(rc)return rc;
    if(modeset_done){pending=2;b_queued=b;}else b_front=b;
    modeset_done=1;need_rects=0;fit_shown=fit_mode;
    return 0;
}
