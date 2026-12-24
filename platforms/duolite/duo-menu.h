// SPDX-License-Identifier: GPL-3.0-or-later
// The menu rasterizer fills a single 4:3 pair. Keep that buffer out of the
// display planes. Republish changed pixels even after the first menu flip.
static void platform_menu_pixels(int hires) {
    for(int s=0;s<2;s++){
        duo_allocate(&duo_menu[s],s,1);
        struct buf *b=&duo_menu[s].gl;
        struct duo_rect from={0,s*PH,PW,PH};
        if(!hires)screen_rect(s,&from.x,&from.y,&from.w,&from.h);
        int flip=!hires && !vk_direct;
        int w=duo_width(s),h=duo_height(s);
        duo_copy((uint32_t*)b->map,b->stride/4,w,h,!s,
                 flip?m_px+(size_t)(FH-1)*m_pitch:m_px,flip?-m_pitch:m_pitch,
                 from,duo_fit(w,h,from.w,from.h,0,0),0,0);
    }
}
static int commit_menu_hires(uint32_t fb) {
    (void)fb;
    return duo_pair(duo_menu[0].gl.fb,duo_menu[1].gl.fb,0);
}
static void commit_fb(uint32_t fb) {
    if(commit_menu_hires(fb))say("Duo pause menu flip failed");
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
