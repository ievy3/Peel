// SPDX-License-Identifier: GPL-3.0-or-later
// Included by peel.c. The menu and the fixed-size top image use identical
// KMS coordinates and rotation. Only their framebuffer IDs differ.
#pragma once
static uint32_t game_fb(int b,int s) {
    return s ? fixed_low?low_panel[b].fb:bufs[b].fb : fixed_top?top_panel[b].fb:bufs[b].fb;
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

// s is the physical panel here: the menu stays in place when the game screens are swapped.
static void native_panel(drmModeAtomicReq *r,int s) { native_panel_at(r,s^screens_swapped,s*PH); }

// Called only on the GL thread, before publishing this slot. The source is
// bottom-up. Reverse Y during the blit so the display never needs reflection.
static void compose_top(int b) {
    int x,y,w,h,cut=top_cut(fit_mode),height=240*FW/400;
    panel_rect(0,&x,&y,&w,&h);
    int rows=frame_margin(b),band=rows?hud_band(y,h):0,border=border_on() && (w!=PW || h!=PH);
    int read_fb,draw_fb;
    glGetIntegerv(0x8CAA,&read_fb); // READ_FRAMEBUFFER_BINDING
    glGetIntegerv(0x8CA6,&draw_fb); // DRAW_FRAMEBUFFER_BINDING
    int scissor=glIsEnabled(0x0C11);
    if (scissor) glDisable(0x0C11);
    glBindFramebuffer(0x8CA8,bufs[b].fbo);
    if (fixed_low) {
        int sx,sy,sw,sh; screen_rect(1,&sx,&sy,&sw,&sh);
        glBindFramebuffer(0x8CA9,low_panel[b].fbo);
        glBlitFramebuffer(sx,FH-sy,sx+sw,FH-sy-sh,0,0,PW,PH,0x4000,nearest_panel?0x2600:0x2601);
    }
    if (!fixed_top) goto done;
    glBindFramebuffer(0x8CA9,top_panel[b].fbo);
    if (border && top_art==BORDER_PNG) {
        glBindFramebuffer(0x8CA8,art_fb);
        glBlitFramebuffer(0,0,art_width,art_height,0,0,PW,PH,0x4000,0x2601);
        glBindFramebuffer(0x8CA8,bufs[b].fbo);
    } else if (w!=PW || h!=PH) {
        uint32_t c=border?border_rgb[top_art]:0;
        const float color[4]={(c>>16)/255.f,(c>>8&255)/255.f,(c&255)/255.f,1};
        int mask[4];
        glGetIntegerv(0x0C23,mask); // COLOR_WRITEMASK
        glColorMask(1,1,1,1);
        glClearBufferfv(0x1800,0,color);
        glColorMask(mask[0],mask[1],mask[2],mask[3]);
    }
    if (border && rows) {
        // Keep the border around the counter: copy only its own box from the margin rows.
        int box=bufs[b].hud_width<FW-2*cut?bufs[b].hud_width:FW-2*cut;
        glBlitFramebuffer(cut,FH+rows,cut+box,FH,x,y-band,x+box*w/(FW-2*cut),y,0x4000,nearest_panel?0x2600:0x2601);
        glBlitFramebuffer(cut,FH,FW-cut,FH-height,x,y,x+w,y+h,0x4000,nearest_panel?0x2600:0x2601);
    } else glBlitFramebuffer(cut,FH+rows,FW-cut,FH-height,x,y-band,x+w,y+h,0x4000,nearest_panel?0x2600:0x2601);
done:
    glBindFramebuffer(0x8CA8,read_fb);
    glBindFramebuffer(0x8CA9,draw_fb);
    if (scissor) glEnable(0x0C11);
    panel_fit[b]=fit_mode;
}
