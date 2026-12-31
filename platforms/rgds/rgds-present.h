// SPDX-License-Identifier: GPL-3.0-or-later
static int hud_band(int y,int h) { int band=(PH-h)/2; return y<band?y:band; }
static int hud_margin(void) {
#ifdef PEEL_HUD_ON_PICTURE
    return 0;
#endif
    int x,y,w,h;
    panel_rect(0,&x,&y,&w,&h);
    int rows=margin_rows((int)(240*(FW/400.0)),hud_band(y,h),h);
    return !hud_refused && rows<=hud_capacity ? rows : 0;
}
static int frame_margin(int b) {
    return bufs[b].hud_rows && bufs[b].hud_rows==hud_margin()?bufs[b].hud_rows:0;
}
#include "top-panel.h"
#include "vk-border.h"
static void panel_box(int s, int *box) {
    screen_rect(s,box,box+1,box+2,box+3);
    if (!s) { int cut=top_cut(fit_mode); box[0]+=cut; box[2]-=cut*2; }
    panel_rect(s,box+4,box+5,box+6,box+7);
}
// Optional Vulkan bridge contract. Only publish a layout for a slot
// whose native-size copy the GPU will submit with that slot's fence.
__attribute__((visibility("default"))) int peel_vk_nearest_v1(int *layout,int commit) {
    if(!nearest_panel || !vk_direct)return 0;
    struct pixel_layout *slot=&pixels[pixel_index];
    if(commit){
        memcpy(slot->panel,layout,sizeof slot->panel);
        slot->active=1;
        return 1;
    }
    pthread_mutex_lock(&mx);
    for(int s=0;s<2;s++) panel_box(s,layout+8*s);
    layout[16]=PW;layout[17]=PH;
    pthread_mutex_unlock(&mx);
    return 1;
}
static void nearest_rects(drmModeAtomicReq *r,int b,int s) {
    struct screen *c=&scr[s];
    const int *box=pixels[b].panel[s];
    int x=box[4],y=box[5],w=box[6],h=box[7];
    drmModeAtomicAddProperty(r,c->plane,c->p_crtc,c->crtc);
    drmModeAtomicAddProperty(r,c->plane,c->p_sx,0);
    drmModeAtomicAddProperty(r,c->plane,c->p_sy,(uint64_t)(FH+s*PH)<<16);
    drmModeAtomicAddProperty(r,c->plane,c->p_sw,(uint64_t)w<<16);
    drmModeAtomicAddProperty(r,c->plane,c->p_sh,(uint64_t)h<<16);
    drmModeAtomicAddProperty(r,c->plane,c->p_cx,x);
    drmModeAtomicAddProperty(r,c->plane,c->p_cy,y);
    drmModeAtomicAddProperty(r,c->plane,c->p_cw,w);
    drmModeAtomicAddProperty(r,c->plane,c->p_ch,h);
    if(c->p_rot && c->rot_0) drmModeAtomicAddProperty(r,c->plane,c->p_rot,c->rot_0);
}
static void plane_rects(drmModeAtomicReq *r, struct screen *c, int s, int rows) {
    int sx, sy, sw, sh, dx, dy, dw, dh;
    screen_rect(s, &sx, &sy, &sw, &sh); panel_rect(s, &dx, &dy, &dw, &dh);
    if (s == 0) { int cut = top_cut(fit_mode); sx += cut; sw -= 2 * cut; }
    // 코어는 아래가 원점(GL)으로 그리므로 버퍼 안에서는 위아래가 뒤집혀 있다: 자를 곳을 뒤집어 잡고, 플레인이 다시 뒤집는다
    int my = vk_direct ? sy : FH - (sy + sh);
    if (!s && rows) { int band=hud_band(dy,dh); sh+=rows; dh+=band; dy-=band; }
    drmModeAtomicAddProperty(r, c->plane, c->p_crtc, c->crtc);
    drmModeAtomicAddProperty(r, c->plane, c->p_sx, (uint64_t)sx << 16); drmModeAtomicAddProperty(r, c->plane, c->p_sy, (uint64_t)my << 16);
    drmModeAtomicAddProperty(r, c->plane, c->p_sw, (uint64_t)sw << 16); drmModeAtomicAddProperty(r, c->plane, c->p_sh, (uint64_t)sh << 16);
    drmModeAtomicAddProperty(r, c->plane, c->p_cx, dx); drmModeAtomicAddProperty(r, c->plane, c->p_cy, dy);
    drmModeAtomicAddProperty(r, c->plane, c->p_cw, dw); drmModeAtomicAddProperty(r, c->plane, c->p_ch, dh);
    drmModeAtomicAddProperty(r, c->plane, c->p_rot, c->rot_0 | (vk_direct ? 0 : c->rot_reflect_y));
    if (!modeset_done) say("%s: 버퍼 (%d,%d %dx%d) -> 패널 (%d,%d %dx%d)", c->name, sx, my, sw, sh, dx, dy, dw, dh);
}
static void game_rects(drmModeAtomicReq *r, int s, int rows) {
    if (s ? fixed_low : fixed_top) native_panel_at(r,s,0);
    else plane_rects(r,&scr[s],s,rows);
}
// The first flip after a menu can reuse a frame prepared before a fit
// change. Restore each panel's nearest copy only if its crop and output
// still match. In particular the lower panel need not follow a top crop.
static void scanout_rects(drmModeAtomicReq *r, int b, int s, int rows) {
    if (vk_direct && pixels[b].active) {
        int box[8];
        panel_box(s,box);
        if (!memcmp(box,pixels[b].panel[s],sizeof box)) {
            nearest_rects(r,b,s);
            return;
        }
    }
    game_rects(r,s,rows);
}
// The presenter holds mx here. Leave unfinished copies queued for its
// normal busy retry instead of blocking the emulation and audio threads.
static int fence_ready(int fd) {
    struct pollfd p={fd,POLLIN,0};
    int n=poll(&p,1,0);
    if (!n || (n<0 && errno==EINTR)) return -EBUSY;
    if (n<0) return -errno;
    if (!(p.revents&POLLIN) || (p.revents&(POLLERR|POLLHUP|POLLNVAL))) return -EIO;
    return 0;
}
// 코어 버퍼 b 를 두 패널에 올린다. 0 = 됨. (mx 를 쥔 채 부른다)
static int present(int b) {
    int rows=frame_margin(b);
    if (!fixed_top && rows!=hud_shown) need_rects=1;
    // Some KMS drivers expose IN_FENCE_FD but reject it on a particular
    // plane combination. Retry that frame with a completed copy before
    // dropping the counter, changing fit or giving up the frame.
    static int cpu_fences;
    int fence = vk_direct ? vk_fence[b] : -1;
    if (fence >= 0 && (cpu_fences || !(scr[0].p_in_fence && scr[1].p_in_fence))) {
        if (modeset_done) {
            int status=fence_ready(fence);
            if (status) return status;
        } else vk_wait(b);
        fence = -1;
    }
    drmModeAtomicReq *r = drmModeAtomicAlloc();
    if (!r) return -ENOMEM;
    // 첫 번째는 패널을 켜는 일(오래 걸릴 수 있음)이라 끝날 때까지 기다린다. 그 뒤는 기다리지 않고 플립 이벤트를 받는다
    unsigned flags = modeset_done ? DRM_MODE_ATOMIC_NONBLOCK | DRM_MODE_PAGE_FLIP_EVENT : DRM_MODE_ATOMIC_ALLOW_MODESET;
    for (int s = 0; s < 2; s++) {
        struct screen *c = &scr[s];
        if (!modeset_done) {
            drmModeAtomicAddProperty(r, c->conn, c->n_crtc, c->crtc);
            drmModeAtomicAddProperty(r, c->crtc, c->c_mode, c->blob);
            drmModeAtomicAddProperty(r, c->crtc, c->c_active, 1);
        }
        drmModeAtomicAddProperty(r, c->plane, c->p_fb, game_fb(b,s));
        if (fence >= 0 && c->p_in_fence) drmModeAtomicAddProperty(r, c->plane, c->p_in_fence, (uint64_t)fence);
        if (need_rects || (vk_direct && nearest_panel)) scanout_rects(r,b,s,rows);
    }
    double t = now();
    int e = vk_direct ? border_commit(r,flags,1) :
            drmModeAtomicCommit(drm_fd, r, flags, NULL);
    commit_cost += now() - t;
    drmModeAtomicFree(r);
    if (fence >= 0 && (e == -EINVAL || e == -EOPNOTSUPP)) {
        cpu_fences=1;
        e=present(b);
        if (e && e!=-EBUSY) cpu_fences=0;
        else say("Vulkan scanout: KMS rejected input fence, using completed copies");
        return e;
    }
    if (e && !fixed_top && e!=-EBUSY && need_rects && rows) {
        hud_refused=1;
        say("Display rejected HUD margin, keeping the in-frame counter");
        return present(b);
    }
    if (e && !fixed_top && e != -EBUSY && need_rects && fit_mode != FIT_ASPECT) {   // refused rectangles: go back to keep-aspect
        say("screen fit: %s commit failed (%s), back to aspect", fit_name[fit_mode], strerror(-e));
        meter.invalid=1; fit_mode = FIT_ASPECT;
        return present(b);
    }
    if (e) return e;
    if (modeset_done) { pending = 2; b_queued = b; } else b_front = b;
    hud_shown=rows;
    if (fixed_top) fit_shown=panel_fit[b];
    else if (need_rects) fit_shown = fit_mode;
    modeset_done = 1; need_rects = 0;
    return 0;
}
// 화면 스레드: 플립 이벤트를 받고, 앞 플립이 끝나 있으면 기다리던 그림(b_ready)을 바로 올린다
