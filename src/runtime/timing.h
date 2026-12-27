// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define TRIAL_US 180000000ULL
struct intervals {
    uint64_t us, holds, held, worst, frames, gaps;
};
enum trial_phase { TR_IDLE, TR_ARMED, TR_RUNNING, TR_DONE, TR_INTERRUPTED };
// One sample represents one distinct game buffer presented by the lower CRTC.
// Input latency is a poll-to-next-top-flip estimate, not physical display latency.
struct panel_sample {
    uint64_t us,held,gaps,lag_us,inputs;
    uint64_t shader_us,checks,reused,wait_us,scaled;
    unsigned cpu_plus_one,gpu_plus_one,core_samples,render_samples,defects;
};
struct render_sample_v1 {
    uint32_t size,version;
    uint64_t wait_us,scaled,defects;
};
static inline void panel_count(struct panel_sample* p,uint64_t dt) {
    ++p->gaps;
    p->us+=dt;
    if (dt>=100000) p->held+=dt;
}
static inline void panel_lag(struct panel_sample* p,uint64_t us) {
    p->lag_us+=us;
    ++p->inputs;
}
static inline void panel_temperature(struct panel_sample* p,int cpu,int gpu) {
    if(cpu>=0 && cpu<=150 && (unsigned)cpu+1>p->cpu_plus_one)p->cpu_plus_one=cpu+1;
    if(gpu>=0 && gpu<=150 && (unsigned)gpu+1>p->gpu_plus_one)p->gpu_plus_one=gpu+1;
}
static inline void panel_render_delta(struct panel_sample* p,const struct render_sample_v1* start,
                                     const struct render_sample_v1* end) {
    if(start->version!=1 || end->version!=1 || start->size<sizeof(*start) || end->size<sizeof(*end) ||
       end->wait_us<start->wait_us || end->scaled<start->scaled || end->defects<start->defects) return;
    ++p->render_samples;
    p->wait_us+=end->wait_us-start->wait_us;
    p->scaled+=end->scaled-start->scaled;
    if(end->defects>start->defects)p->defects=1;
}
struct display_meter {
    struct panel_sample panels,test_panels;
    uint64_t bottom_frame,bottom_last,input_frame,input_at,end_frame;
    struct intervals run, trial;
    uint64_t last, frame, startup, thread_us, sampled_us;
    int phase, invalid, external_stop;
    double hz;
    unsigned scale_mode, scale_status;
    int audio_measured;
    uint64_t audio_recoveries, audio_drop_ms, audio_stretch_ms;
};

static inline void meter_bottom(struct display_meter* m,uint64_t ts,long frame) {
    if (!ts || frame<=0 || (uint64_t)frame<=m->bottom_frame) return;
    if(m->bottom_last && ts<=m->bottom_last) {m->invalid=1;m->bottom_last=0;}
    if(m->bottom_last) {
        panel_count(&m->panels,ts-m->bottom_last);
        if(m->phase==TR_RUNNING || (m->phase==TR_DONE && (uint64_t)frame==m->end_frame))
            panel_count(&m->test_panels,ts-m->bottom_last);
    }
    m->bottom_last=ts;
    m->bottom_frame=frame;
}
static inline void meter_input(struct display_meter* m,uint64_t ts,uint64_t frame) {
    if (!m->input_at) {m->input_at=ts;m->input_frame=frame;}
}
static inline void count_interval(struct intervals* s,uint64_t dt,uint64_t frames) {
    s->us+=dt;
    s->frames+=frames;
    ++s->gaps;
    if (dt>s->worst) s->worst=dt;
    if (dt>=100000) { ++s->holds; s->held+=dt; }
}
// Only the top CRTC completing a NEW game frame advances the clock.
// The same buffer can be committed again when returning from the menu.
static inline void meter_flip(struct display_meter* m,uint64_t ts,long frame,uint64_t since_launch) {
    if (!ts || frame<=0 || (uint64_t)frame<=m->frame) return;
    if (!m->frame) m->startup=since_launch;
    if(m->input_at && (uint64_t)frame>=m->input_frame) {
        if(ts>=m->input_at && ts-m->input_at<5000000) {
            panel_lag(&m->panels,ts-m->input_at);
            if(m->phase==TR_RUNNING)panel_lag(&m->test_panels,ts-m->input_at);
        }
        m->input_at=0;
    }
    if (m->last && ts<=m->last) { m->invalid=1; m->last=0; }
    if (m->last) {
        uint64_t dt=ts-m->last, df=(uint64_t)frame-m->frame;
        count_interval(&m->run,dt,df);
        if (m->phase==TR_RUNNING) {
            count_interval(&m->trial,dt,df);
            if (m->trial.us>=TRIAL_US) {m->phase=TR_DONE;m->end_frame=frame;}
        }
    }
    if (m->phase==TR_ARMED) m->phase=TR_RUNNING;
    m->last=ts;
    m->frame=frame;
}
static inline void meter_break(struct display_meter* m) {
    m->last=m->bottom_last=m->input_at=0;
    if (m->phase==TR_RUNNING || m->phase==TR_ARMED) m->phase=TR_INTERRUPTED;
}
static inline void meter_arm(struct display_meter* m) {
    memset(&m->trial,0,sizeof m->trial);
    memset(&m->test_panels,0,sizeof m->test_panels);
    m->last=m->bottom_last=m->input_at=m->end_frame=0;
    m->phase=TR_ARMED;
}

struct shader_report { long long blocked, skipped; };
static inline long long report_number(const char* line,const char* key) {
    const char* p=strstr(line,key);
    if (!p) return -1;
    p+=strlen(key);
    if (*p<'0'||*p>'9') return -1;
    long long n=0;
    while (*p>='0' && *p<='9') {
        if (n>999999999999LL) return -1;
        n=n*10+(*p++-'0');
    }
    return (!*p || *p==' ' || *p=='\r')?n:-1;
}
// Read only the current launch's redirected fd after the core has shut down.
static inline struct shader_report shader_tail(int fd) {
    struct shader_report result={-1,-1};
    if (fd<0) return result;
    off_t end=lseek(fd,0,SEEK_END);
    if (end<=0) return result;
    char buf[65537];
    off_t start=end>65536?end-65536:0;
    ssize_t n=pread(fd,buf,sizeof buf-1,start);
    if (n<=0) return result;
    buf[n]=0;
    for (char *p=buf,*e; (e=strchr(p,'\n')); p=e+1) {
        *e=0;
        if ((p!=buf || !start) && strstr(p,"peel-gl mode=")) {
            result.blocked=report_number(p," blocked_us=");
            result.skipped=report_number(p," skipped_draws=");
        }
    }
    return result;
}
#ifdef __cplusplus
extern "C" {
#endif
int card_scale_profile(const char* path,const char** top_min,const char** bottom_min);
static inline int card_scale_mode(const char* path) { return card_scale_profile(path,0,0); }
int lab_begin(const char* path,const char* context);
int lab_matches(int position,const char* loaded);
int card_restore_mode(void);
// A successful write returns a static diagnosis code for the log.
const char* lab_finish(const struct display_meter* meter,struct shader_report shader);
#ifdef __cplusplus
}
#endif
