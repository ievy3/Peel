// SPDX-License-Identifier: GPL-3.0-or-later
// Vulkan output: Peel makes the KMS buffers, the core imports them and copies the finished frame in.
// The core's counterpart is vk_gl_bridge.cpp (peel_vk_scanout_*_v2). Same slot rules as the GL buffers.
#pragma once
#include "fence-wait.h"
struct vk_scanout { int32_t fd; uint32_t width,height,pitch,generation; uint64_t size; };
static int vk_fence[NBUF]={-1,-1,-1,-1,-1};
_Static_assert(NBUF==5,"four to go round and the one kept aside");
static uint32_t vk_handle[NBUF],vk_generation[NBUF];
static long vk_frames,vk_fenced,vk_stale;
// The buffers are remade on the main thread; the core may ask for one on its decoder thread.
static pthread_mutex_t vk_mx=PTHREAD_MUTEX_INITIALIZER;
// The original frame stays available for pause, screenshots and restores.
// On request the GPU puts the two scaled views below it in the same DMA buffer.
struct pixel_layout {int panel[2][8];int active;};
static struct pixel_layout pixels[NBUF];
static int pixel_index;
static void vk_buf_make(int i,int w,int h) {
    static uint32_t generation;
    struct buf *b=&bufs[i];
    struct drm_mode_create_dumb c={.width=w,.height=h,.bpp=32};
    pixels[i].active=0;
#ifdef PEEL_VK_IMAGE_BUFFERS // the core draws into the buffer as an image of the frame's size
    const int views=0;
#else
    const int views=PEEL_VK_SCANOUT_FB && nearest_panel;
#endif
    if(views){
        if(c.width<(unsigned)PW)c.width=PW;
        c.height+=2*PH;
    }
    if(ioctl(drm_fd,DRM_IOCTL_MODE_CREATE_DUMB,&c)) die("dumb buffer %dx%d: %s",w,h,strerror(errno));
    struct drm_mode_map_dumb m={.handle=c.handle};
    if(ioctl(drm_fd,DRM_IOCTL_MODE_MAP_DUMB,&m)) die("dumb buffer map: %s",strerror(errno));
    b->map=mmap(NULL,c.size,PROT_READ|PROT_WRITE,MAP_SHARED,drm_fd,m.offset);
    if(b->map==MAP_FAILED) die("dumb buffer mmap: %s",strerror(errno));
    memset(b->map,0,c.size);
#if PEEL_VK_SCANOUT_FB
    uint32_t hd[4]={c.handle},st[4]={c.pitch},of[4]={0};
    if(drmModeAddFB2(drm_fd,c.width,c.height,DRM_FORMAT_XBGR8888,hd,st,of,&b->fb,0)) die("dumb AddFB2: %s",strerror(errno));
#endif
    if(drmPrimeHandleToFD(drm_fd,c.handle,DRM_CLOEXEC|DRM_RDWR,&b->dma_fd)) die("dumb export: %s",strerror(errno));
    b->stride=c.pitch; b->length=c.size;
    vk_handle[i]=c.handle; vk_fence[i]=-1; vk_generation[i]=++generation;
}
static void vk_late(int step) {
    long left=-1; char line[96];
    FILE *f=fopen("/proc/meminfo","re");
    if(f) { while(fgets(line,sizeof line,f) && sscanf(line,"MemAvailable: %ld",&left)!=1){} fclose(f); }
    say("Vulkan scanout fence late: %d s, available_kib=%ld",step*5,left);
    log_drain(logf_,200);
}
static void vk_wait(int i) {
    struct fence_wait w;
    if(vk_fence[i]<0) return;
    if(!fence_wait(vk_fence[i],5000,4,vk_late,&w))
        die("Vulkan scanout fence failed (slot %d, poll %d, events %x, late %d)",i,w.result,w.revents,w.steps);
}
static void vk_buf_free(int i) {
    struct buf *b=&bufs[i];
    vk_wait(i);
    if(vk_fence[i]>=0) close(vk_fence[i]);
    vk_fence[i]=-1;
    munmap(b->map,b->length); close(b->dma_fd);
#if PEEL_VK_SCANOUT_FB
    drmModeRmFB(drm_fd,b->fb);
#endif
    struct drm_mode_destroy_dumb d={.handle=vk_handle[i]};
    ioctl(drm_fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);
    memset(b,0,sizeof *b);
}
// Called by the core inside retro_run. Without a spare slot on the main thread; with one on the core's decoder
// thread, which the core keeps from overlapping with submit (one image on its way at most).
__attribute__((visibility("default"))) int peel_vk_scanout_acquire_v2(struct vk_scanout *out) {
    if(!vk_direct) return -1;
    pthread_mutex_lock(&vk_mx);
    const int i=vk_spare>=0 ? vk_spare : cur;
    vk_wait(i);         // a frame that was replaced before it was shown may still be copied into
    struct buf *b=&bufs[i];
    pixel_index=i;
    pixels[i].active=0;
    *out=(struct vk_scanout){b->dma_fd,FW,FH,b->stride,vk_generation[i],b->length};
    pthread_mutex_unlock(&vk_mx);
    return i;
}
__attribute__((visibility("default"))) int peel_vk_scanout_submit_v2(int index,int fence) {
    if(vk_spare>=0 && index==vk_spare) { vk_spare=cur; cur=index; }
    if(index!=cur) {    // copied into a buffer that was remade since: not shown
        if(fence>=0) close(fence);
        vk_stale++;
        return 0;
    }
    if(vk_fence[cur]>=0) close(vk_fence[cur]);
    vk_fence[cur]=fence;
    vk_frames++; vk_fenced+=fence>=0;
    return 1;
}
// What Peel draws over the game: layer 0 the FPS label, layer 1 a notice. Drawn here, copied into the next frames by
// the core on the GPU. Top row first, R in the low byte.
// The presenter also reads the counter. Never block it on a scanout fence.
static pthread_mutex_t ov_mx=PTHREAD_MUTEX_INITIALIZER;
enum { OV_N=2, OV_PX=96*1024 };
static struct { int on,x,y,w,h,bar; uint32_t px[OV_PX]; } ov_layer[OV_N];
static uint32_t ov_c;
static int ov_x,ov_y,ov_w,ov_h;
static void ov_off(int l) { pthread_mutex_lock(&ov_mx); ov_layer[l].on=0; pthread_mutex_unlock(&ov_mx); }
// Starts a label of w x h at x,y from the top; 0: does not fit, nothing to draw
static int ov_begin(int l,int x,int y,int w,int h,int bar) {
    if(x<0 || y<0 || w<=0 || h<=0 || x+w>(bar?PW:FW) || y+h>(bar?bar:FH) || w*h>OV_PX) {
        ov_off(l); return 0;
    }
    pthread_mutex_lock(&ov_mx);
    ov_layer[l].bar=bar;
    ov_layer[l].x=x; ov_layer[l].y=y; ov_layer[l].w=w; ov_layer[l].h=h; ov_layer[l].on=1;
    return 1;
}
static int ov_open(int l,int x,int y,int w,int h) { return ov_begin(l,x,y,w,h,0); }
static void ov_close(void) { pthread_mutex_unlock(&ov_mx); }
// The three GL calls the FPS label is drawn with, same arguments (rows counted from the bottom)
static void ov_scissor(int x,int y,int w,int h) { if(!vk_direct) glScissor(x,y,w,h); ov_x=x; ov_y=y; ov_w=w; ov_h=h; }
static void ov_color(float r,float g,float b,float a) {
    if(!vk_direct) { glClearColor(r,g,b,a); return; }
    ov_c=0xff000000u|(uint32_t)(b*255+.5f)<<16|(uint32_t)(g*255+.5f)<<8|(uint32_t)(r*255+.5f);
}
static void ov_clear(void) {
    if(!vk_direct) { glClear(0x4000); return; }
    const int x0=ov_x-ov_layer[0].x, y0=FH-ov_y-ov_h-ov_layer[0].y, w=ov_layer[0].w, h=ov_layer[0].h;
    for(int y=y0<0?0:y0;y<y0+ov_h && y<h;y++)
        for(int x=x0<0?0:x0;x<x0+ov_w && x<w;x++) ov_layer[0].px[y*w+x]=ov_c;
}
// Called by the core where it composes. box: x y w h. Returns the number of pixels copied out.
__attribute__((visibility("default"))) int peel_vk_overlay_v1(int l,int box[4],uint32_t *px,int cap) {
    int n=0;
    if(l<0 || l>=OV_N) return -1;
    pthread_mutex_lock(&ov_mx);
    if(ov_layer[l].on && !ov_layer[l].bar && (n=ov_layer[l].w*ov_layer[l].h)<=cap) {
        box[0]=ov_layer[l].x; box[1]=ov_layer[l].y; box[2]=ov_layer[l].w; box[3]=ov_layer[l].h;
        memcpy(px,ov_layer[l].px,(size_t)n*4);
    } else n=0;
    pthread_mutex_unlock(&ov_mx);
    return n;
}
// Called by the core when Vulkan cannot start: nothing would ever be shown
__attribute__((visibility("default"))) void peel_vk_failed_v1(const char *why) { die("Vulkan did not start: %s",why); }
// Top row first in memory. Callers want GL's order, bottom row first.
static void vk_read(int i,unsigned char *rgba) {
    struct buf *b=&bufs[i];
    vk_wait(i);
    struct dma_buf_sync sync={.flags=DMA_BUF_SYNC_START|DMA_BUF_SYNC_READ};
    ioctl(b->dma_fd,DMA_BUF_IOCTL_SYNC,&sync);
    for(int y=0;y<FH;y++) memcpy(rgba+(size_t)(FH-1-y)*FW*4,b->map+(size_t)y*b->stride,(size_t)FW*4);
    sync.flags=DMA_BUF_SYNC_END|DMA_BUF_SYNC_READ;
    ioctl(b->dma_fd,DMA_BUF_IOCTL_SYNC,&sync);
}
