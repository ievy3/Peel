// SPDX-License-Identifier: GPL-3.0-or-later
// This header replaces the fixed-size RGDS game scanout in the staged frontend.
#include "duo-layout.h"
static void screen_rect(int,int*,int*,int*,int*);
static int platform_hud_capacity(int w) { (void)w; return 0; }
static int vk_hud_bar(void) { return 0; } // No additional overlay plane on MSM.
struct duo_surface {
    struct buf gl;
    uint32_t handle;
};
static struct duo_surface duo_frames[2][NBUF],duo_menu[2][2];

static void duo_allocate(struct duo_surface *target,int s,int software) {
    struct buf *b=&target->gl;
    if(b->fb)return;
    unsigned w=scr[s].mode.hdisplay,h=scr[s].mode.vdisplay;
    if(!software){buf_make(b,w,h,0);return;}
    struct drm_mode_create_dumb c={.width=w,.height=h,.bpp=32};
    if(drmIoctl(drm_fd,DRM_IOCTL_MODE_CREATE_DUMB,&c))die("Duo framebuffer: %s",strerror(errno));
    target->handle=c.handle;b->stride=c.pitch;b->length=c.size;
    uint32_t hd[4]={c.handle},st[4]={c.pitch},of[4]={0};
    struct drm_mode_map_dumb m={.handle=c.handle};
    if(drmModeAddFB2(drm_fd,w,h,DRM_FORMAT_XRGB8888,hd,st,of,&b->fb,0) ||
       drmIoctl(drm_fd,DRM_IOCTL_MODE_MAP_DUMB,&m))die("Duo FB setup: %s",strerror(errno));
    b->map=mmap(NULL,c.size,PROT_READ|PROT_WRITE,MAP_SHARED,drm_fd,m.offset);
    if(b->map==MAP_FAILED)die("Duo framebuffer mmap");
    memset(b->map,0,c.size);
}
static void duo_release(void) {
    for(int s=0;s<2;s++)for(int i=0;i<NBUF+2;i++){
        struct duo_surface *t=i>=NBUF?&duo_menu[s][i-NBUF]:&duo_frames[s][i];
        if(!t->gl.fb)continue;
        if(!t->handle){buf_free(&t->gl);continue;}
        munmap(t->gl.map,t->gl.length);
        drmModeRmFB(drm_fd,t->gl.fb);
        struct drm_mode_destroy_dumb d={.handle=t->handle};
        drmIoctl(drm_fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);
    }
}
static int duo_gpu;
static void panels_setup(void) {
    if(vk_direct && !duo_frames[0][0].handle && strcmp(envs("PEEL_DUO_VK_GPU","1"),"0")) {
        if(!egl_ctx)egl_open();
        duo_gpu=1;
        for(int i=0;i<NBUF;i++) {
            struct buf *b=&bufs[i];
            b->img=duo_import(eglCreateImageKHR,glEGLImageTargetTexture2DOES,
                              egl_dpy,b->dma_fd,FW,FH,b->stride,&b->tex);
            if(!b->img || !b->tex) {
                if(duo_frames[0][0].gl.bo)die("Duo DMA reimport failed");
                say("Duo DMA import failed 0x%x; using CPU",eglGetError());
                duo_gpu=0;
                break;
            }
        }
    }
    if(vk_direct)say("Duo Vulkan compositor=%s",duo_gpu?"dma-gles":"cpu");
    fixed_top=fixed_low=0;
    screens_swapped=!!want_swap;
    for(int s=0;s<2;s++)for(int i=0;i<NBUF;i++)
        duo_allocate(&duo_frames[s][i],s,vk_direct && !duo_gpu);
}
static void layout_apply(int b) {
    (void)b;
    if(layout_dirty){layout_dirty=0;screens_swapped=!!want_swap;}
}
static int duo_width(int s){return s?PW:scr[0].mode.vdisplay;}
static int duo_height(int s){return s?PH:scr[0].mode.hdisplay;}
static struct duo_rect duo_dest(int image,int sw,int sh) {
    int s=image^screens_swapped;
    int w=duo_width(s),h=duo_height(s);
    if(!image && fit_mode==FIT_16_10)return duo_fit(w,h,16,10,0,top_edge);
    if(!image && fit_mode==FIT_HALF)return duo_fit(w,h,1024,690,0,top_edge);
    return duo_fit(w,h,sw,sh,!image && (fit_mode==FIT_STRETCH || fit_mode==FIT_CROP),image?0:top_edge);
}
static void duo_source_rect(int image,struct duo_rect* from,struct duo_rect* to) {
    screen_rect(image,&from->x,&from->y,&from->w,&from->h);
    if(!image && fit_mode==FIT_CROP) {
        int w=duo_width(screens_swapped),h=duo_height(screens_swapped);
        if(from->w*h>from->h*w) {
            int keep=from->h*w/h;
            from->x+=(from->w-keep)/2;from->w=keep;
        } else {
            int keep=from->w*h/w;
            from->y+=(from->h-keep)/2;from->h=keep;
        }
    }
    *to=duo_dest(image,from->w,from->h);
}
// Compose on the producer thread before publishing the slot. The present
// thread only touches framebuffer IDs, never GL state or a decoder-owned slot.
static void platform_compose(int b) {
    struct buf *in=&bufs[b];
    struct dma_buf_sync sync={.flags=DMA_BUF_SYNC_START|DMA_BUF_SYNC_READ};
    if(vk_direct) {
        vk_wait(b);
        if(!duo_gpu && ioctl(in->dma_fd,DMA_BUF_IOCTL_SYNC,&sync))die("Vulkan DMA read start");
    }
    for(int s=0;s<2;s++) {
        int image=s^screens_swapped;
        struct duo_rect from,to;
        duo_source_rect(image,&from,&to);
        struct buf *out=&duo_frames[s][b].gl;
        uint32_t bg=(!image && top_art>BORDER_PNG && top_art<BORDER_N)?border_rgb[top_art]:0;
        if(vk_direct && !duo_gpu)
            duo_copy((uint32_t*)out->map,out->stride/4,duo_width(s),duo_height(s),!s,
                     (const uint32_t*)in->map,in->stride/4,from,to,1,bg);
        else if(vk_direct)
            duo_draw_dma(in->tex,out->fbo,duo_width(s),duo_height(s),!s,from,to,bg);
        else
            duo_draw(in->tex,out->fbo,duo_width(s),duo_height(s),!s,from,to,FW,FH,bg);
    }
    if(duo_gpu) {
        // The Vulkan producer can immediately reuse an unpublished slot.
        // Complete both reads before returning ownership to it.
        glFinish();
    } else if(vk_direct){
        sync.flags=DMA_BUF_SYNC_END|DMA_BUF_SYNC_READ;
        if(ioctl(in->dma_fd,DMA_BUF_IOCTL_SYNC,&sync))die("Vulkan DMA read end");
    }
}
// Serial modeset for DSI-1 then DP-1, as in the Duo Lite OS. Later commits
// change FB_ID only. Each CRTC emits one event for a changed framebuffer.
static int duo_pair(uint32_t top,uint32_t bottom,unsigned flags) {
    uint32_t ids[]={top,bottom};
    if(!modeset_done) {
        for(int s=0;s<2;s++){
            struct screen *c=&scr[s];
            if(drmModeSetCrtc(drm_fd,c->crtc,ids[s],0,0,&c->conn,1,&c->mode))return -errno;
        }
        return 0;
    }
    drmModeAtomicReq *r=drmModeAtomicAlloc();
    if(!r)return -ENOMEM;
    int rc=0;
    for(int s=0;s<2;s++)if(ids[s] &&
       drmModeAtomicAddProperty(r,scr[s].plane,scr[s].p_fb,ids[s])<0)rc=-EINVAL;
    if(!rc)rc=drmModeAtomicCommit(drm_fd,r,flags,NULL);
    drmModeAtomicFree(r);
    return rc;
}
static int duo_flip(int b,unsigned flags) {
    return duo_pair(duo_frames[0][b].gl.fb,duo_frames[1][b].gl.fb,flags);
}
