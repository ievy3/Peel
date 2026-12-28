// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The display controller can get stuck reporting a scanout underflow
// (POST_BUF_EMPTY) far more often than it refreshes. The interrupts then
// take most of CPU0 until the panels are switched off and on again.
// Two panels normally cause about 120 interrupts a second.
enum { STORM_RATE = 20000, STORM_PERIOD = 5, STORM_SAMPLES = 2, STORM_LIMIT = 3 };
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

// Switch both panels off and on around the frame already on screen. Called
// on the emulation thread. Returns 0, or a negative error. *dark is set
// when the panels were switched off and could not be switched on again.
static int display_restart(int *dark) {
    *dark=0;
    presenter_stop();
    int b=b_front, e=-ENODATA;
    if(b>=0) {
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
