// SPDX-License-Identifier: GPL-3.0-or-later
// The production flip path is included by verify.sh. No DRM device is required.
#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stddef.h>
typedef struct { int fb,fences; } drmModeAtomicReq;
static drmModeAtomicReq req;
static int drm_fd,duo_gpu=1,modeset_done,vk_fence[]={71};
static int waited,sets,commits,errors,reject,oom;
static struct screen { int crtc,conn,mode,plane,p_fb,p_in_fence; }
    scr[2]={{1,2,3,4,5,6},{7,8,9,10,11,12}};
static struct { struct { uint32_t fb; } gl; } duo_frames[2][1];
#define say(...) (++errors)
static void vk_wait(int b) { assert(b==0); ++waited; }
static int drmModeSetCrtc(int fd,int crtc,uint32_t fb,int x,int y,int *conn,int count,int *mode) {
    assert(fd==drm_fd && !x && !y && count==1 && waited==1);
    struct screen *s=&scr[sets++];
    assert(crtc==s->crtc && conn==&s->conn && mode==&s->mode && fb==100U+sets);
    return 0;
}
static drmModeAtomicReq *drmModeAtomicAlloc(void) {
    req=(drmModeAtomicReq){0};
    return oom?NULL:&req;
}
static int drmModeAtomicAddProperty(drmModeAtomicReq *r,int plane,int prop,uint64_t value) {
    int s=plane==scr[1].plane;
    assert(r==&req && plane==scr[s].plane);
    if(prop==scr[s].p_fb) {
        assert(value==101U+s);
        r->fb|=1<<s;
    } else {
        assert(prop==scr[s].p_in_fence && value==71);
        r->fences|=1<<s;
    }
    return 0;
}
static int drmModeAtomicCommit(int fd,drmModeAtomicReq *r,unsigned flags,void *data) {
    assert(fd==drm_fd && flags==9 && !data && r->fb==3);
    assert(r->fences==0 || r->fences==3);
    ++commits;
    return r->fences?reject:0;
}
static void drmModeAtomicFree(drmModeAtomicReq *r) { assert(r==&req); }
#include "flip.inc"
int main(void) {
    duo_frames[0][0].gl.fb=101;
    duo_frames[1][0].gl.fb=102;
    assert(!duo_flip(0,0) && sets==2 && waited==1);
    modeset_done=1;
    assert(!duo_flip(0,9) && req.fences==3 && waited==1 && commits==1);
    reject=-EBUSY;
    assert(duo_flip(0,9)==-EBUSY && waited==1 && commits==2 && !errors);
    oom=1;
    assert(duo_flip(0,9)==-ENOMEM && waited==1 && commits==2 && !errors);
    oom=0;
    reject=-EINVAL;
    assert(!duo_flip(0,9) && waited==2 && commits==4 && errors==1 && !req.fences);
    assert(!duo_flip(0,9) && waited==3 && commits==5 && errors==1 && !req.fences);
    duo_gpu=0;
    assert(!duo_flip(0,9) && waited==3 && commits==6 && !req.fences);
    assert(vk_fence[0]==71);
    duo_gpu=1;
    vk_fence[0]=-1;
    assert(!duo_flip(0,9) && waited==3 && commits==7 && !req.fences);
}
