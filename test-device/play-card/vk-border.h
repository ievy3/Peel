// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Vulkan hands the game buffers straight to the two primary planes. Keep the
// picture in one immutable XRGB framebuffer, scanning only the uncovered rows.
static uint32_t border_fb;
static int border_art;
struct border_band { int y,h; };
static int border_bands(struct border_band out[2],int y,int h) {
    int n=0;
    if(y>0) out[n++]=(struct border_band){0,y};
    if(y+h<PH) out[n++]=(struct border_band){y+h,PH-y-h};
    return n;
}

static void border_release(void) {
    if(border_fb) drmModeRmFB(drm_fd,border_fb);
    border_fb=0;
    border_art=BORDER_OFF;
}

// Only at startup or while paused. The framebuffer holds the GEM reference
// after we release the mapping and dumb handle.
static void border_prepare(void) {
    if(top_art==border_art) return;
    border_release();
    if(!top_art) return;
    struct drm_mode_create_dumb c={.width=PW,.height=PH,.bpp=32};
    if(!drmIoctl(drm_fd,DRM_IOCTL_MODE_CREATE_DUMB,&c)) {
        struct drm_mode_map_dumb map={.handle=c.handle};
        if(!drmIoctl(drm_fd,DRM_IOCTL_MODE_MAP_DUMB,&map)) {
            void *px=mmap(NULL,c.size,PROT_WRITE,MAP_SHARED,drm_fd,map.offset);
            if(px!=MAP_FAILED) {
                uint32_t handles[4]={c.handle},pitch[4]={c.pitch},offset[4]={0};
                if(border_paint(px,c.pitch/4,0,0) &&
                   !drmModeAddFB2(drm_fd,PW,PH,DRM_FORMAT_XRGB8888,handles,pitch,offset,&border_fb,0))
                    border_art=top_art;
                munmap(px,c.size);
            }
        }
        struct drm_mode_destroy_dumb d={.handle=c.handle};
        drmIoctl(drm_fd,DRM_IOCTL_MODE_DESTROY_DUMB,&d);
    }
    if(!border_fb) say("Vulkan KMS border unavailable, keeping black bars");
}

enum { B_FB,B_CRTC,B_SX,B_SY,B_SW,B_SH,B_X,B_Y,B_W,B_H,B_PROPS };
struct border_plane { uint32_t id,prop[B_PROPS]; };
static struct border_plane border_live[2];

static int border_candidate(struct border_plane *out,const drmModePlane *p) {
    if(!(p->possible_crtcs&scr[0].crtc_mask)) return 0;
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

static int border_set(drmModeAtomicReq *r,struct border_plane p,struct border_band band) {
    uint64_t value[B_PROPS]={border_fb,scr[0].crtc,0,(uint64_t)band.y<<16,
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
static int border_attach(drmModeAtomicReq *base,unsigned flags,struct border_band bands[2],int n) {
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
            if(border_detach(r,a.id,b.id) && border_set(r,a,bands[0]) &&
               (n==1 || border_set(r,b,bands[1])) &&
               !drmModeAtomicCommit(drm_fd,r,test,NULL) && !drmModeAtomicCommit(drm_fd,r,flags,NULL)) {
                border_live[0]=a; border_live[1]=b;
                say("Vulkan KMS border fb=%u crtc=%u planes=%u,%u",border_fb,scr[0].crtc,a.id,b.id);
                ok=1;
            }
            drmModeAtomicFree(r);
        }
    }
    free(planes);
    return ok;
}

// Called on rectangle changes, pause/resume and shutdown. Ordinary page flips
// leave the overlay state alone. Never sacrifice a game mode for a border.
static int border_commit(drmModeAtomicReq *r,unsigned flags,int game) {
    if(!border_fb && !border_live[0].id) return drmModeAtomicCommit(drm_fd,r,flags,NULL);
    if(game && border_fb) {
        int x,y,w,h;
        panel_rect(0,&x,&y,&w,&h);
        struct border_band bands[2];
        int n=border_bands(bands,y,h);
        if(n) {
            if(border_attach(r,flags,bands,n)) return 0;
            say("Vulkan KMS border rejected, keeping black bars");
        }
    }
    if(!border_detach(r,0,0)) return -ENOMEM;
    int e=drmModeAtomicCommit(drm_fd,r,flags,NULL);
    if(!e) memset(border_live,0,sizeof border_live);
    return e;
}
