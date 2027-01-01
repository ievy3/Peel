// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The display controller can get stuck reporting a scanout underflow
// (POST_BUF_EMPTY) far more often than it refreshes. The interrupts then
// take most of CPU0. In a storm that was measured, the plane showing the
// upper picture caused it: it stopped when that plane was taken off, and
// came back with it, also after both panels had been off for 10 seconds.
// Another plane showed the same picture without a storm.
// Two panels normally cause about 120 interrupts a second.
enum { STORM_RATE = 20000, STORM_PERIOD = 2, STORM_SAMPLES = 2, STORM_LIMIT = 3 };
struct storm_watch {
    double next, last;
    long long count;
    int high, tries, check;
};

// Sum of the per-CPU counts on the display controller's line, or -1.
static long long storm_count(FILE *f) {
    char line[512];
    while(fgets(line,sizeof line,f)) {
        char *p=strchr(line,':');
        if(!p || !strstr(p,".vop"))continue;
        long long total=0;
        for(++p;;) {
            char *end;
            long long n=strtoll(p,&end,10);
            if(end==p || (*end!=' ' && *end!='\n'))break;
            total+=n;
            p=end;
        }
        return total;
    }
    return -1;
}
static long long storm_read(void) {
    FILE *f=fopen("/proc/interrupts","r");
    if(!f)return -1;
    long long count=storm_count(f);
    fclose(f);
    return count;
}

// Returns the rate once it stayed above the limit for consecutive samples,
// otherwise 0. A menu, a blocked frame or sleep starts a new measurement.
static long long storm_sample(struct storm_watch *w,long long count,double t,long long limit) {
    double elapsed=t-w->last;
    long long before=w->count;
    int valid=w->last>0 && before>=0 && count>=before && elapsed<2*STORM_PERIOD;
    w->last=t;
    w->count=count;
    w->next=t+STORM_PERIOD;
    if(!valid || elapsed<=0) { w->high=0; return 0; }
    long long rate=(long long)((count-before)/elapsed);
    if(w->check) {
        w->check=0;
        say("Display interrupts after restart rate=%lld",rate);
    }
    if(rate<limit) { w->high=0; return 0; }
    if(++w->high<STORM_SAMPLES || w->tries>=STORM_LIMIT)return 0;
    return rate;
}
static void storm_done(struct storm_watch *w) {
    ++w->tries;
    w->high=0;
    w->last=0;
    w->next=0;
    w->check=1;
}

// Measured over a quarter of a second, about 15 refreshes.
static int storm_now(long long limit) {
    long long before=storm_read();
    double t=now();
    usleep(250000);
    long long after=storm_read();
    return before>=0 && after>=before && (after-before)/(now()-t)>=limit;
}

// Show frame b on the upper panel through the plane in next, in one commit
// that leaves both panels on. The caller restores scr[0] on an error.
static int storm_move(const struct screen *next,int b) {
    struct screen old=scr[0];
    drmModeAtomicReq *r=drmModeAtomicAlloc();
    if(!r) return -ENOMEM;
    scr[0]=*next;
    int e=0;
    if(old.plane!=next->plane && (drmModeAtomicAddProperty(r,old.plane,old.p_fb,0)<0 ||
       drmModeAtomicAddProperty(r,old.plane,old.p_crtc,0)<0 ||
       (old.p_rot && old.rot_0 && drmModeAtomicAddProperty(r,old.plane,old.p_rot,old.rot_0)<0)))
        e=-ENOMEM;
    if(!e && drmModeAtomicAddProperty(r,next->plane,next->p_fb,game_fb(b,0))<0) e=-ENOMEM;
    if(!e) {
        scanout_rects(r,b,0,hud_shown);
        e=border_commit(r,0,0);         // also takes the border's planes off
    }
    drmModeAtomicFree(r);
    need_rects=1;                       // the next frame sets both panels again
    return e;
}

// A storm outlasts the game. Until the next boot, which empties /run, start on
// the plane that was calm: its id comes first, then those that were not.
#ifndef STORM_FILE
#define STORM_FILE "/run/peel-planes"
#endif
static void storm_remember(void) {
    FILE *f=fopen(STORM_FILE ".new","w");
    if(!f) return;
    int bad=fprintf(f,"%u",scr[0].plane)<0;
    for(int i=0;i<plane_bad_n;i++) bad|=fprintf(f," %u",plane_bad[i])<0;
    bad|=fclose(f)!=0;
    if(bad || rename(STORM_FILE ".new",STORM_FILE)) unlink(STORM_FILE ".new");
}
static int storm_list(FILE *f,uint32_t *use) {
    unsigned id;
    if(fscanf(f,"%u",&id)!=1 || !id) return 0;
    *use=id;
    while(fscanf(f,"%u",&id)==1) plane_mark_bad(id);
    return plane_bad_n>0 && !plane_is_bad(*use);
}
// Whether the upper panel can use this plane, with its properties in *next.
static int storm_usable(uint32_t id,struct screen *next) {
    if(id==scr[0].plane || id==scr[1].plane || plane_is_bad(id)) return 0;
    drmModePlane *p=drmModeGetPlane(drm_fd,id);
    struct border_plane unused;
    int usable=p && border_candidate(&unused,p);
    if(p) drmModeFreePlane(p);
    if(!usable) return 0;
    *next=scr[0];
    next->plane=id;
    next->rot_0=next->rot_reflect_y=0;
    plane_lookup(next);
    // OpenGL frames are upside down and need the plane to turn them over.
    return next->p_rot && next->rot_0 && (vk_direct || next->rot_reflect_y);
}
// Before the first frame.
static void storm_recall(void) {
    FILE *f=fopen(STORM_FILE,"r");
    if(!f) return;
    uint32_t use;
    struct screen next;
    int ok=storm_list(f,&use);
    fclose(f);
    if(!ok || !plane_is_bad(scr[0].plane) || !storm_usable(use,&next)) return;
    say("Display storm earlier: upper picture on plane %u instead of %u",use,scr[0].plane);
    scr[0]=next;
}

// Try the other planes the upper panel can use. Returns 1 once one of them
// shows the picture without a storm, otherwise the old plane is back.
static int storm_other_plane(int b,long long limit) {
    const struct screen old=scr[0];
    // The border has planes of its own: first look whether one of those did it.
    uint32_t border[2]={border_live[0].id,border_live[1].id};
    if(border[0] || border[1]) {
        if(!storm_move(&old,b) && !storm_now(limit)) {
            for(int i=0;i<2;i++) plane_mark_bad(border[i]);
            storm_remember();
            say("Display storm: planes %u,%u of the border caused it",border[0],border[1]);
            return 1;
        }
    }
    drmModePlaneRes *res=drmModeGetPlaneResources(drm_fd);
    int calm=0;
    for(unsigned i=0;res && !calm && i<res->count_planes;i++) {
        uint32_t id=res->planes[i];
        struct screen next;
        if(!storm_usable(id,&next)) continue;
        int e=storm_move(&next,b);
        if(e) { scr[0]=old; continue; }
        calm=!storm_now(limit);
        say("Display storm: upper picture on plane %u instead of %u, %s",id,old.plane,calm?"calm":"still there");
        if(calm) { plane_mark_bad(old.plane); storm_remember(); }
        else {
            plane_mark_bad(id);
            int back=storm_move(&old,b);
            if(back) { say("Display storm: cannot go back (%s)",strerror(-back)); break; }
        }
    }
    if(res) drmModeFreePlaneResources(res);
    return calm;
}

// Called on the emulation thread. Returns 0, or a negative error. *dark is
// set when the panels were switched off and could not be switched on again.
static int storm_clear(int *dark,long long limit) {
    *dark=0;
    presenter_stop();
    int b=b_front, e=-ENODATA;
    if(b>=0 && storm_other_plane(b,limit)) e=0;
    else if(b>=0) {
        // Switch both panels off and on around the frame already on screen.
        drmModeAtomicReq *r=drmModeAtomicAlloc();
        e=r?0:-ENOMEM;
        for(int s=0;r && s<2;s++) {
            struct screen *c=&scr[s];
            drmModeAtomicAddProperty(r,c->plane,c->p_fb,0);
            drmModeAtomicAddProperty(r,c->plane,c->p_crtc,0);
            drmModeAtomicAddProperty(r,c->conn,c->n_crtc,0);
            drmModeAtomicAddProperty(r,c->crtc,c->c_mode,0);
            drmModeAtomicAddProperty(r,c->crtc,c->c_active,0);
        }
        if(r) {
            e=border_commit(r,DRM_MODE_ATOMIC_ALLOW_MODESET,0);
            drmModeAtomicFree(r);
        }
        if(!e) {
            usleep(50000);
            modeset_done=0;
            for(int i=0;i<20;i++) {
                need_rects=1;
                if(!(e=present(b)))break;
                usleep(50000);
            }
            *dark=e!=0;
        }
    }
    if(!*dark)presenter_start();
    return e;
}
