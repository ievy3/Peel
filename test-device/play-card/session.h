// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scale-readout.h"
// A frame is one retro_run, including frames without a new picture.
// Speed changes never advance the emulated clock or add frames to the display.
static int ff_limit=1, ff_active, fps_preferred=1;
static const char *const ff_caps[]={"1.5","2","3","4","unlimited"};
static int ff_choice(const char *s) {
    for (int i=0;i<5;i++) if (s && !strcmp(ff_caps[i],s)) return i;
    return 1;
}
#define FF_CATCH_UP 0.1 // seconds of fast-forward debt a light frame may make up
struct ff_clock { double deadline; int setting; };
static double ff_deadline(struct ff_clock *clock,int cap,double hz,double start,double end) {
    static const double factor[]={1.5,2,3,4};
    if (cap<0 || cap>=4 || !(hz>=1 && hz<=1000)) {
        clock->deadline=0;
        return 0;
    }
    double step=1.0/(hz*factor[cap]);
    // Keep the deadline across scheduler jitter and across the uneven frames of
    // a game that draws every other frame: a light frame makes up for a heavy one
    // before it, so the limit is what the game gets on average (#27). Debt older
    // than FF_CATCH_UP is dropped: after a pause, a load or a setting change the
    // limit starts afresh and never catches up with a long burst.
    if (!clock->deadline || clock->setting!=cap || start-clock->deadline>=FF_CATCH_UP)
        clock->deadline=start;
    clock->setting=cap;
    clock->deadline+=step;
    if (end>=clock->deadline) return 0;
    return clock->deadline;
}
static void ff_wait(double target) {
    if (!target) return;
    time_t sec=(time_t)target;
    struct timespec ts={sec,(long)((target-sec)*1e9)};
    while (!quit_req && !menu_req && clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&ts,NULL)==EINTR) {}
}
static void overlay_toggle(void) { fps_on=fps_on?0:fps_preferred; }
static void overlay_set(int mode) {
    fps_on=mode;
    if (mode) fps_preferred=mode;
}
static int temperature_read(const char *path) {
    FILE *in=fopen(path,"r");
    if (!in) return -1;
    long mc=-1;
    int ok=fscanf(in,"%ld",&mc);
    fclose(in);
    return ok==1 && mc>=0 && mc<=150000 ? (int)((mc+500)/1000) : -1;
}
struct overlay_temps { int cpu, gpu; };
struct thermal_reader {
    int initialized;
    char path[2][128];
    double next;
    struct overlay_temps cached;
};

// Discover by sensor type once. Zone order varies between kernels.
static struct overlay_temps overlay_temperatures(struct thermal_reader *reader, const char *root, double t) {
    if (!reader->initialized) {
        for (int i=0;i<16 && (!reader->path[0][0] || !reader->path[1][0]);++i) {
            char file[128],type[64];
            snprintf(file,sizeof file,"%s/thermal_zone%d/type",root,i);
            FILE *in=fopen(file,"r");
            if (!in) continue;
            int ok=fscanf(in,"%63s",type);
            fclose(in);
            if (ok!=1) continue;
            int which=!strncasecmp(type,"cpu",3)?0:!strncasecmp(type,"gpu",3)?1:-1;
            if (which>=0 && !reader->path[which][0])
                snprintf(reader->path[which],sizeof reader->path[which],"%s/thermal_zone%d/temp",root,i);
        }
        reader->initialized=1;
        reader->next=t;
    }
    if (t>=reader->next) {
        reader->cached.cpu=reader->path[0][0]?temperature_read(reader->path[0]):-1;
        reader->cached.gpu=reader->path[1][0]?temperature_read(reader->path[1]):-1;
        reader->next=t+1;
    }
    return reader->cached;
}

// A game frame is a guest top-screen swap. A retro_run advances emulation
// even if the renderer holds the previous buffer. Neither is a KMS flip.
struct fps_meter {
    double time, rate;
    long frame;
    uint64_t swaps;
    int valid, game;
};
static inline void fps_sample(struct fps_meter* m, double t, long frame, int valid, uint64_t swaps) {
    double seconds=t-m->time;
    m->game=-1;
    m->rate=-1;
    if (m->frame && seconds>0 && frame>m->frame) {
        m->rate=(frame-m->frame)/seconds;
        if (valid && m->valid && swaps>=m->swaps) {
            double fps=(swaps-m->swaps)/seconds;
            m->game=fps>=999 ? 999 : (int)(fps+0.5);
        }
    }
    m->time=t; m->frame=frame; m->valid=valid; m->swaps=swaps;
}

// 999FPS EMU999%, two scales (14), two temperatures (20), details (14).
enum { OVERLAY_CAPACITY=14+14+20+14 };
struct overlay_text {
    uint16_t glyph[OVERLAY_CAPACITY];
    int count, speed_at, cpu_at, gpu_at, top_at, bottom_at;
};
static struct overlay_text overlay_glyphs(int v,int pct,struct overlay_temps temp,unsigned status,int compact) {
    static const uint16_t dg[]={075557,022222,071747,071717,055711,074717,074757,071111,075757,075717};
    struct overlay_text text={.cpu_at=-1,.gpu_at=-1,.top_at=-1,.bottom_at=-1};
    uint16_t *gs=text.glyph;
    int n=0;
    if (v>999) v=999;
    if (pct>999) pct=999;
    if (v<0) { gs[n++]=000700; gs[n++]=000700; }
    else {
        if (v>=100) gs[n++]=dg[v/100];
        gs[n++]=dg[v/10%10]; gs[n++]=dg[v%10];
    }
    gs[n++]=074744; // F
    if (compact<2) { gs[n++]=075744; gs[n++]=074717; } // PS
    gs[n++]=0;
    text.speed_at=n;
    if (compact<2) { gs[n++]=074747; gs[n++]=057755; gs[n++]=055557; } // EMU
    if (pct<0) { gs[n++]=000700; gs[n++]=000700; }
    else {
        if (pct>=100) gs[n++]=dg[pct/100];
        if (pct>=10) gs[n++]=dg[pct/10%10];
        gs[n++]=dg[pct%10];
    }
    gs[n++]=051245;
    // Only the live bits describe this frame. Peak and change counts survive recovery.
    // Keep both readings the same width so switching levels never moves the sensors.
    if ((status&1) && !(status&16)) {
        for (int bottom=0;bottom<2;++bottom) {
            unsigned value=scale_quarters(status,bottom)*25;
            gs[n++]=0;
            if (bottom) text.bottom_at=n; else text.top_at=n;
            gs[n++]=0; // fps_draw renders a wider up/down arrow here.
            gs[n++]=dg[value/100]; gs[n++]=000002;
            gs[n++]=dg[value/10%10]; gs[n++]=dg[value%10];
            gs[n++]=005250; // multiplication sign
        }
    }
    for (int i=0;i<2;i++) {
        int t=i?temp.gpu:temp.cpu;
        if (t<0 || t>150) continue;
        gs[n++]=0;
        if (i) text.gpu_at=n; else text.cpu_at=n;
        gs[n++]=i?034557:074447;
        if (!compact) { gs[n++]=075744; gs[n++]=055557; gs[n++]=0; }
        if (t>=100) gs[n++]=dg[t/100];
        if (t>=10) gs[n++]=dg[t/10%10];
        gs[n++]=dg[t%10]; gs[n++]=025200; gs[n++]=074447;
    }
    text.count=n;
    return text;
}

// The graph is sampled only for Detailed. Each column is one retro_run.
struct hud_stats {
    int ms[16],head,peak,last_peak,ram;
    double start,cpu;
    uint64_t blocked,wait;
    uint16_t hint;
};
static struct hud_stats hud;
static inline uint16_t hud_hint(int cooling,uint64_t blocked,uint64_t wait,double cpu) {
    if(cooling)return 072222; // T: active frequency cooling
    if(blocked>=16000 && blocked>=wait)return 074717; // S: shader wait
    if(wait>=16000)return 034557; // G: render wait
    return cpu>=0.9?074447:0; // C: main thread busy
}
static inline void hud_detail(struct overlay_text* text,const struct hud_stats* h) {
    static const uint16_t dg[]={075557,022222,071747,071717,055711,074717,074757,071111,075757,075717};
    int n=text->count;
    if(n>OVERLAY_CAPACITY-14)return;
    uint16_t *g=text->glyph;
    for(int i=0;i<2;i++) {
        int v=i?h->last_peak:h->ram;
        v=v<0?0:v>999?999:v;
        g[n++]=0;
        if(v>=100)g[n++]=dg[v/100];
        if(v>=10)g[n++]=dg[v/10%10];
        g[n++]=dg[v%10];g[n++]=057755;
        if(i)g[n++]=074717;
    }
    g[n++]=0;g[n++]=h->hint;
    text->count=n;
}
