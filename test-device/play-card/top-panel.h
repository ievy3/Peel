// SPDX-License-Identifier: GPL-3.0-or-later
// Included by peel.c. The menu and the fixed-size top image use identical
// KMS coordinates and rotation. Only their framebuffer IDs differ.
#pragma once
static int panel_fit[NBUF];
static uint32_t game_fb(int b,int s) {
    return fixed_top && !s ? top_panel[b].fb : bufs[b].fb;
}
static void native_panel_at(drmModeAtomicReq *r,int s,int source_y) {
    struct screen *c=&scr[s];
    drmModeAtomicAddProperty(r, c->plane, c->p_crtc, c->crtc);
    drmModeAtomicAddProperty(r, c->plane, c->p_sx, 0); drmModeAtomicAddProperty(r, c->plane, c->p_sy, (uint64_t)source_y << 16);
    drmModeAtomicAddProperty(r, c->plane, c->p_sw, (uint64_t)PW << 16); drmModeAtomicAddProperty(r, c->plane, c->p_sh, (uint64_t)PH << 16);
    drmModeAtomicAddProperty(r, c->plane, c->p_cx, 0); drmModeAtomicAddProperty(r, c->plane, c->p_cy, 0);
    drmModeAtomicAddProperty(r, c->plane, c->p_cw, PW); drmModeAtomicAddProperty(r, c->plane, c->p_ch, PH);
    if (c->p_rot && c->rot_0) drmModeAtomicAddProperty(r, c->plane, c->p_rot, c->rot_0);
}

static void native_panel(drmModeAtomicReq *r,int s) { native_panel_at(r,s,s*PH); }

// Called only on the GL thread, before publishing this slot. The source is
// bottom-up. Reverse Y during the blit so the display never needs reflection.
static void compose_top(int b) {
    int x,y,w,h,cut=top_cut(fit_mode),height=240*FW/400;
    panel_rect(0,&x,&y,&w,&h);
    int rows=frame_margin(b);
    if (rows) { h+=y; y=0; }
    int read_fb,draw_fb;
    glGetIntegerv(0x8CAA,&read_fb); // READ_FRAMEBUFFER_BINDING
    glGetIntegerv(0x8CA6,&draw_fb); // DRAW_FRAMEBUFFER_BINDING
    int scissor=glIsEnabled(0x0C11);
    if (scissor) glDisable(0x0C11);
    glBindFramebuffer(0x8CA8,bufs[b].fbo);
    glBindFramebuffer(0x8CA9,top_panel[b].fbo);
    if (top_art && art_fb && (w!=PW || h!=PH)) {
        glBindFramebuffer(0x8CA8,art_fb);
        glBlitFramebuffer(0,0,art_width,art_height,0,0,PW,PH,0x4000,0x2601);
        glBindFramebuffer(0x8CA8,bufs[b].fbo);
    } else if (w!=PW || h!=PH) {
        const float black[4]={0,0,0,1};
        int mask[4];
        glGetIntegerv(0x0C23,mask); // COLOR_WRITEMASK
        glColorMask(1,1,1,1);
        glClearBufferfv(0x1800,0,black);
        glColorMask(mask[0],mask[1],mask[2],mask[3]);
    }
    glBlitFramebuffer(cut,FH+rows,FW-cut,FH-height,x,y,x+w,y+h,0x4000,0x2601);
    glBindFramebuffer(0x8CA8,read_fb);
    glBindFramebuffer(0x8CA9,draw_fb);
    if (scissor) glEnable(0x0C11);
    panel_fit[b]=fit_mode;
}
