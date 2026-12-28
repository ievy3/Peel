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
    duo_margins_reset();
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
static int duo_gpu,duo_fences;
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
    duo_fences=duo_gpu && scr[0].p_in_fence && scr[1].p_in_fence &&
               strcmp(envs("PEEL_DUO_FENCE","1"),"0") && duo_sync_setup(egl_dpy,egl_gpa);
    if(vk_direct)say("Duo Vulkan compositor=%s fences=%d",duo_gpu?"dma-gles":"cpu",duo_fences);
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
static struct duo_rect duo_dest(int image,int s,int sw,int sh) {
    int w=duo_width(s),h=duo_height(s);
    // Swapped, the touch picture sits on the wide panel and follows the fit too. The fits that
    // crop leave it whole, since buttons near its edges must stay in reach.
    if(image && !s) {
        if(fit_mode==FIT_16_10)return duo_fit(w,h,16,10,0,0);
        return duo_fit(w,h,sw,sh,fit_mode==FIT_STRETCH,0);
    }
    if(!image && fit_mode==FIT_16_10)return duo_fit(w,h,16,10,0,top_edge);
    if(!image && fit_mode==FIT_HALF)return duo_fit(w,h,1024,690,0,top_edge);
    return duo_fit(w,h,sw,sh,!image && (fit_mode==FIT_STRETCH || fit_mode==FIT_CROP),image?0:top_edge);
}
// Panel s shows the image. The menu keeps the top image on the upper panel when they are swapped.
static void duo_source_rect(int image,int s,struct duo_rect* from,struct duo_rect* to) {
    screen_rect(image,&from->x,&from->y,&from->w,&from->h);
    if(!image && fit_mode==FIT_CROP) {
        int w=duo_width(s),h=duo_height(s);
        if(from->w*h>from->h*w) {
            int keep=from->h*w/h;
            from->x+=(from->w-keep)/2;from->w=keep;
        } else {
            int keep=from->w*h/w;
            from->y+=(from->h-keep)/2;from->h=keep;
        }
    }
    *to=duo_dest(image,s,from->w,from->h);
}
static uint32_t duo_background(int image) {
    return (!image && top_art>BORDER_PNG && top_art<BORDER_N)?border_rgb[top_art]:0;
}
// Trace only: when the GPU finished the game image and its composition.
static long frame_no;
#include <linux/sync_file.h>
static struct { long frame; int fd[2]; } duo_done[16];
static double duo_fence_time(int fd) {
    struct sync_fence_info one[4]={0};
    struct sync_file_info info={.num_fences=4,.sync_fence_info=(uintptr_t)one};
    if(fd<0 || ioctl(fd,SYNC_IOC_FILE_INFO,&info) || info.status!=1)return 0;
    uint64_t last=0;
    for(unsigned i=0;i<info.num_fences && i<4;i++)if(one[i].timestamp_ns>last)last=one[i].timestamp_ns;
    return last*1e-9-t_start;
}
static void duo_trace(int slot,int stage,int fence,long frame) {
    if(!trf)return;
    if(!stage) {
        if(duo_done[slot].frame)
            fprintf(trf,"S %ld %.4f %.4f\n",duo_done[slot].frame,
                    duo_fence_time(duo_done[slot].fd[0]),duo_fence_time(duo_done[slot].fd[1]));
        for(int i=0;i<2;i++)if(duo_done[slot].frame && duo_done[slot].fd[i]>=0)close(duo_done[slot].fd[i]);
        duo_done[slot].frame=frame;duo_done[slot].fd[1]=-1;
    }
    duo_done[slot].fd[stage]=fence>=0?fcntl(fence,F_DUPFD_CLOEXEC,0):-1;
}
// Compose on the producer thread before publishing the slot. The present
// thread uses the framebuffer IDs and submitted fence, never GL state.
static void platform_compose(int b) {
    struct buf *in=&bufs[b];
    struct dma_buf_sync sync={.flags=DMA_BUF_SYNC_START|DMA_BUF_SYNC_READ};
    static int gpu_wait=-1;
    if(gpu_wait<0)gpu_wait=strcmp(envs("PEEL_DUO_GPU_WAIT","1"),"0")!=0;
    if(vk_direct) {
        duo_trace(frame_no&15,0,vk_fence[b],frame_no);
        // Let the GPU order the composition after the game image. Waiting here
        // would put emulation, decoding and rendering one after another.
        if(gpu_wait && duo_fences && vk_fence[b]>=0) {
            int rc=duo_wait_fence(egl_dpy,vk_fence[b]);
            if(rc)vk_fence[b]=-1;
            if(rc<0)die("Duo GPU fence wait failed");
            if(!rc){gpu_wait=0;say("Duo GPU fence wait unavailable, waiting on the CPU");}
        }
        vk_wait(b);
        if(!duo_gpu && ioctl(in->dma_fd,DMA_BUF_IOCTL_SYNC,&sync))die("Vulkan DMA read start");
    }
    const int swapped=screens_swapped;
    for(int s=0;s<2;s++) {
        int image=s^swapped;
        struct duo_rect from,to;
        duo_source_rect(image,s,&from,&to);
        struct buf *out=&duo_frames[s][b].gl;
        uint32_t bg=duo_background(image);
        if(vk_direct && !duo_gpu)
            duo_copy((uint32_t*)out->map,out->stride/4,duo_width(s),duo_height(s),!s,
                     (const uint32_t*)in->map,in->stride/4,from,to,1,bg);
        else if(vk_direct)
            duo_draw_dma(in->tex,out->fbo,duo_width(s),duo_height(s),!s,from,to,bg);
        else
            duo_draw(in->tex,out->fbo,duo_width(s),duo_height(s),!s,from,to,FW,FH,bg);
    }
    if(duo_gpu) {
        // The source fence has signalled or the GPU waits for it. Reuse the slot's fence for
        // both GPU reads. vk_wait also covers a frame dropped before KMS.
        if(vk_fence[b]>=0)close(vk_fence[b]);
        vk_fence[b]=-1;
        if(duo_fences) {
            int fd=duo_draw_fence(egl_dpy);
            if(fd>=0) {
                vk_fence[b]=fd;
                duo_trace(frame_no&15,1,fd,frame_no);
                return;
            }
            say("Duo fence export failed, using synchronous composition");
            duo_fences=0;
        }
        glFinish();
    } else if(vk_direct){
        sync.flags=DMA_BUF_SYNC_END|DMA_BUF_SYNC_READ;
        if(ioctl(in->dma_fd,DMA_BUF_IOCTL_SYNC,&sync))die("Vulkan DMA read end");
    }
}
// Serial modeset for DSI-1 then DP-1, as in the Duo Lite OS. Later commits
// update FB_ID and optionally IN_FENCE_FD. A changed FB emits one event per CRTC.
static int duo_submit(uint32_t top,uint32_t bottom,unsigned flags,int fence) {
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
    if(fence>=0)for(int s=0;s<2;s++)
        if(drmModeAtomicAddProperty(r,scr[s].plane,scr[s].p_in_fence,(uint64_t)fence)<0)rc=-EINVAL;
    if(!rc)rc=drmModeAtomicCommit(drm_fd,r,flags,NULL);
    drmModeAtomicFree(r);
    return rc;
}
static int duo_pair(uint32_t top,uint32_t bottom,unsigned flags) {
    return duo_submit(top,bottom,flags,-1);
}
static int duo_flip(int b,unsigned flags) {
    uint32_t top=duo_frames[0][b].gl.fb, bottom=duo_frames[1][b].gl.fb;
    if(duo_gpu && vk_fence[b]>=0) {
        static int cpu_wait;
        if(modeset_done && !cpu_wait) {
            int rc=duo_submit(top,bottom,flags,vk_fence[b]);
            if(rc!=-EINVAL && rc!=-EOPNOTSUPP)return rc;
            cpu_wait=1;
            say("Duo KMS rejected input fences, waiting for completion");
        }
        vk_wait(b);
    }
    return duo_pair(top,bottom,flags);
}
