// SPDX-License-Identifier: GPL-3.0-or-later
// Decide which game image goes to which panel and which of them need a panel-sized copy.
// scr[0] always holds the panel that shows the upper game image, scr[1] the lower one.
#pragma once
static void screens_set(int swap) {
    swap=!!swap;
    if(swap==screens_swapped || scr[0].mode.hdisplay!=scr[1].mode.hdisplay ||
       scr[0].mode.vdisplay!=scr[1].mode.vdisplay) return;
    struct screen t=scr[0]; scr[0]=scr[1]; scr[1]=t;
    screens_swapped=swap;
    say("Screens: %s",swap?"swapped":"normal");
}
// buf_make stops the program on failure. Ask for the memory first so a refused border
// only leaves the bars black.
static int panels_make(struct buf *set,int want) {
    if(!want) { for(int i=0;i<NBUF;i++) buf_free(&set[i]); return 0; }
    if(set[0].bo) return 1;
    void *probe[NBUF]; int got=0;
    while(got<NBUF && (probe[got]=gbm_bo_create(gbm,PW,PH,DRM_FORMAT_XRGB8888,1|4|16))) got++;
    for(int i=0;i<got;i++) gbm_bo_destroy(probe[i]);
    if(got<NBUF) { say("Panel buffers unavailable, showing the game directly"); return 0; }
    for(int i=0;i<NBUF;i++) buf_make(&set[i],PW,PH,0);
    return 1;
}
static void panels_setup(void) {
    screens_set(want_swap);
    if(vk_direct) { fixed_top=fixed_low=0; border_prepare(); return; }   // these copies are made with GL
    int fixed=use_fixed_top(PW,PH,getenv("PEEL_FIXED_TOP"));
    fixed_top=panels_make(top_panel,fixed || nearest_panel || border_on());
    fixed_low=panels_make(low_panel,nearest_panel || (fixed && screens_swapped));
    if(fixed_top || fixed_low)
        say("Panel copies: top image %d, bottom image %d, %dx%d, border %d",fixed_top,fixed_low,PW,PH,top_art);
}
// Runs on the GL thread while the menu buffer is on both panels, so no copy is being shown.
static void layout_apply(int b) {
    if(!layout_dirty) return;
    layout_dirty=0;
    if(vk_direct) {
        pthread_mutex_lock(&mx); panels_setup(); panel_fit[b]=-1; need_rects=1; pthread_mutex_unlock(&mx);
        return;
    }
    int view[4],mask[4],tex,read,draw,scissor=glIsEnabled(0x0C11);
    glGetIntegerv(0x0BA2,view); glGetIntegerv(0x0C23,mask); glGetIntegerv(0x8069,&tex);
    glGetIntegerv(0x8CAA,&read); glGetIntegerv(0x8CA6,&draw);
    border_load();
    pthread_mutex_lock(&mx);
    panels_setup();
    panel_fit[b]=-1; need_rects=1;
    pthread_mutex_unlock(&mx);
    glBindTexture(0x0DE1,tex);
    glBindFramebuffer(0x8CA8,read); glBindFramebuffer(0x8CA9,draw);
    glViewport(view[0],view[1],view[2],view[3]);
    glColorMask(mask[0],mask[1],mask[2],mask[3]);
    if(scissor) glEnable(0x0C11);
}
