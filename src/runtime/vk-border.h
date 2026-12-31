// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Vulkan hands the game buffers straight to the two primary planes. Keep the
// picture in one immutable XRGB framebuffer, scanning only the uncovered rows.
struct border_surface {
    uint32_t fb,*px;
    size_t stride,size;
    int height,last_w,last_h;
};
static struct border_surface border_image,bar_buf[2];
static int bar_live=-1;
static int border_art;
struct border_band { int y,h; };
static int border_bands(struct border_band out[2],int y,int h) {
    int n=0;
    if(y>0) out[n++]=(struct border_band){0,y};
    if(y+h<PH) out[n++]=(struct border_band){y+h,PH-y-h};
    return n;
}

static void border_free(struct border_surface *s) {
    if(s->fb) {
        drmModeRmFB(drm_fd,s->fb);
        munmap(s->px,s->size);
    }
    *s=(struct border_surface){0};
}

static void border_release(void) {
    border_free(&border_image);
    for(int i=0;i<2;i++) border_free(&bar_buf[i]);
    bar_live=-1;
    border_art=BORDER_OFF;
}

static int border_make(struct border_surface *s,int height) {
    struct drm_mode_create_dumb c={.width=PW,.height=height,.bpp=32};
    if(drmIoctl(drm_fd,DRM_IOCTL_MODE_CREATE_DUMB,&c)) return 0;
    struct drm_mode_map_dumb map={.handle=c.handle};
    if(!drmIoctl(drm_fd,DRM_IOCTL_MODE_MAP_DUMB,&map)) {
        void *px=mmap(NULL,c.size,PROT_READ|PROT_WRITE,MAP_SHARED,drm_fd,map.offset);
        if(px!=MAP_FAILED) {
            uint32_t handles[4]={c.handle},pitch[4]={c.pitch},offset[4]={0},fb;
            if(!drmModeAddFB2(drm_fd,PW,height,DRM_FORMAT_XRGB8888,handles,pitch,offset,&fb,0))
                *s=(struct border_surface){fb,px,c.pitch/4,c.size,height,0,0};
            else munmap(px,c.size);
        }
    }
    struct drm_mode_destroy_dumb d={.handle=c.handle};
    drmIoctl(drm_fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);
    return s->fb!=0;
}

// Only at startup or while paused. Keep the immutable picture mapped so a
// shorter label can restore its background without decoding the PNG again.
static void border_prepare(void) {
    hud_refused=0;
    if(top_art==border_art) return;
    border_release();
    if(!top_art) return;
    if(border_make(&border_image,PH) && border_paint(border_image.px,border_image.stride,0,0)) border_art=top_art;
    else {
        border_free(&border_image);
        say("Vulkan KMS border unavailable, keeping black bars");
    }
}

static int vk_hud_bar(void) {
    int x,y,w,h;
    panel_rect(0,&x,&y,&w,&h);
    return !hud_refused && y>=7 ? y : 0;
}

// The presenter owns the two strips. It only writes the one not on screen,
// after the last page flip. No extra plane, game readback or GPU wait.
static void bar_paint(struct border_surface *s) {
    const int x=ov_layer[0].x,y=ov_layer[0].y,w=ov_layer[0].w,h=ov_layer[0].h;
    if(s->last_w!=w || s->last_h!=h) {
        for(int j=0;j<s->height;j++) {
            uint32_t *row=s->px+j*s->stride;
            if(border_image.fb) memcpy(row,border_image.px+j*border_image.stride,PW*4);
            else memset(row,0,PW*4);
        }
        s->last_w=w;
        s->last_h=h;
    }
    for(int j=0;j<h;j++) {
        uint32_t *row=s->px+(y+j)*s->stride+x;
        for(int i=0;i<w;i++) {
            uint32_t c=ov_layer[0].px[j*w+i];
            row[i]=((c&255)<<16)|(c&0xff00)|((c>>16)&255);
        }
    }
}

static int bar_next(void) {
    int height=vk_hud_bar();
    if(!height) return -1;
    pthread_mutex_lock(&ov_mx);
    int next=bar_live==0?1:0;
    struct border_surface *s=&bar_buf[next];
    if(!ov_layer[0].on || ov_layer[0].bar!=height) next=-1;
    else {
        if(s->height!=height) border_free(s);
        if(s->fb || border_make(s,height)) bar_paint(s);
        else { hud_refused=1; next=-1; }
    }
    pthread_mutex_unlock(&ov_mx);
    return next;
}

enum { B_FB,B_CRTC,B_SX,B_SY,B_SW,B_SH,B_X,B_Y,B_W,B_H,B_PROPS };
struct border_plane { uint32_t id,prop[B_PROPS]; };
static struct border_plane border_live[2];

// Planes that made the display controller storm (platforms/rgds/rgds-storm.h).
static uint32_t plane_bad[8];
static int plane_bad_n;
static int plane_is_bad(uint32_t id) {
    for(int i=0;i<plane_bad_n;i++) if(plane_bad[i]==id) return 1;
    return 0;
}
static void plane_mark_bad(uint32_t id) {
    if(id && !plane_is_bad(id) && plane_bad_n<8) plane_bad[plane_bad_n++]=id;
}

static int border_candidate(struct border_plane *out,const drmModePlane *p) {
    if(!(p->possible_crtcs&scr[0].crtc_mask) || plane_is_bad(p->plane_id)) return 0;
    for(int i=0;i<2;i++) if(p->plane_id==border_live[i].id) {
        *out=border_live[i];
        return 1;
    }
    if(p->crtc_id || p->fb_id) return 0;
    unsigned i=0;
    while(i<p->count_formats && p->formats[i]!=DRM_FORMAT_XRGB8888) i++;
    if(i==p->count_formats) return 0;
    static const char *const names[B_PROPS]={"FB_ID","CRTC_ID","SRC_X","SRC_Y","SRC_W",
                                           "SRC_H","CRTC_X","CRTC_Y","CRTC_W","CRTC_H"};
    drmModeObjectProperties *props=drmModeObjectGetProperties(drm_fd,p->plane_id,DRM_MODE_OBJECT_PLANE);
    if(!props) return 0;
    int overlay=0;
    *out=(struct border_plane){.id=p->plane_id};
    for(i=0;i<props->count_props;i++) {
        drmModePropertyRes *prop=drmModeGetProperty(drm_fd,props->props[i]);
        if(!prop) continue;
        if(!strcmp(prop->name,"type")) overlay=props->prop_values[i]==DRM_PLANE_TYPE_OVERLAY;
        for(int j=0;j<B_PROPS;j++) if(!strcmp(prop->name,names[j])) out->prop[j]=prop->prop_id;
        drmModeFreeProperty(prop);
    }
    drmModeFreeObjectProperties(props);
    for(i=0;i<B_PROPS;i++) if(!out->prop[i]) return 0;
    return overlay;
}

static int border_set(drmModeAtomicReq *r,struct border_plane p,struct border_band band,uint32_t fb) {
    uint64_t value[B_PROPS]={fb,scr[0].crtc,0,(uint64_t)band.y<<16,
        (uint64_t)PW<<16,(uint64_t)band.h<<16,0,band.y,PW,band.h};
    for(int i=0;i<B_PROPS;i++)
        if(drmModeAtomicAddProperty(r,p.id,p.prop[i],value[i])<0) return 0;
    return 1;
}

static int border_detach(drmModeAtomicReq *r,uint32_t keep1,uint32_t keep2) {
    for(int i=0;i<2;i++) {
        struct border_plane p=border_live[i];
        if(!p.id || p.id==keep1 || p.id==keep2) continue;
        if(drmModeAtomicAddProperty(r,p.id,p.prop[B_FB],0)<0 ||
           drmModeAtomicAddProperty(r,p.id,p.prop[B_CRTC],0)<0) return 0;
    }
    return 1;
}

// Try the complete transaction, including both game planes. Some VOP windows
// advertise XRGB but cannot scan a linear buffer in a given display layout.
static int border_attach(drmModeAtomicReq *base,unsigned flags,struct border_band bands[2],int n,uint32_t first) {
    drmModePlaneRes *res=drmModeGetPlaneResources(drm_fd);
    if(!res) return 0;
    struct border_plane *planes=calloc(res->count_planes,sizeof *planes);
    int count=0,ok=0;
    for(unsigned i=0;planes && i<res->count_planes;i++) {
        drmModePlane *p=drmModeGetPlane(drm_fd,res->planes[i]);
        if(!p) continue;
        count+=border_candidate(&planes[count],p);
        drmModeFreePlane(p);
    }
    drmModeFreePlaneResources(res);
    unsigned test=DRM_MODE_ATOMIC_TEST_ONLY|(flags&DRM_MODE_ATOMIC_ALLOW_MODESET);
    for(int i=0;!ok && i<count;i++) {
        int end=n==1 ? i+2 : count;
        for(int j=i+1;!ok && j<end;j++) {
            struct border_plane a=planes[i],b=n==2?planes[j]:(struct border_plane){0};
            drmModeAtomicReq *r=drmModeAtomicDuplicate(base);
            if(!r) break;
            if(border_detach(r,a.id,b.id) && border_set(r,a,bands[0],first) &&
               (n==1 || border_set(r,b,bands[1],border_image.fb)) &&
               !drmModeAtomicCommit(drm_fd,r,test,NULL) && !drmModeAtomicCommit(drm_fd,r,flags,NULL)) {
                border_live[0]=a; border_live[1]=b;
                say("Vulkan KMS border fb=%u crtc=%u planes=%u,%u",first,scr[0].crtc,a.id,b.id);
                ok=1;
            }
            drmModeAtomicFree(r);
        }
    }
    free(planes);
    return ok;
}

// Probe planes only on layout changes. During play only the upper strip's
// FB_ID changes, in the same atomic commit as the two game buffers.
static int border_commit(drmModeAtomicReq *r,unsigned flags,int game) {
    int next=game && vk_direct ? bar_next() : -1;
    if(game && !need_rects && (flags&DRM_MODE_ATOMIC_NONBLOCK) &&
       (next>=0)==(bar_live>=0)) {
        if(next>=0 && drmModeAtomicAddProperty(r,border_live[0].id,
                border_live[0].prop[B_FB],bar_buf[next].fb)<0) return -ENOMEM;
        int e=drmModeAtomicCommit(drm_fd,r,flags,NULL);
        if(!e) bar_live=next;
        return e;
    }
    if(game && (border_image.fb || next>=0)) {
        int x,y,w,h;
        panel_rect(0,&x,&y,&w,&h);
        struct border_band bands[2];
        int n=border_bands(bands,y,h);
        if(next>=0) {
            if(border_attach(r,flags,bands,border_image.fb?n:1,bar_buf[next].fb)) {
                bar_live=next;
                return 0;
            }
            hud_refused=1;
            say("Vulkan KMS counter unavailable, using in-frame counter");
        }
        if(border_image.fb && n) {
            if(border_attach(r,flags,bands,n,border_image.fb)) { bar_live=-1; return 0; }
            say("Vulkan KMS border rejected, keeping black bars");
        }
    }
    if(!border_detach(r,0,0)) return -ENOMEM;
    int e=drmModeAtomicCommit(drm_fd,r,flags,NULL);
    if(!e) {
        memset(border_live,0,sizeof border_live);
        bar_live=-1;
    }
    return e;
}
