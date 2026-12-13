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
struct display_meter {
    struct intervals run, trial;
    uint64_t last, frame, startup;
    int phase, invalid;
    double hz;
    unsigned scale_mode, scale_status;
};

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
    if (m->last && ts<=m->last) { m->invalid=1; m->last=0; }
    if (m->last) {
        uint64_t dt=ts-m->last, df=(uint64_t)frame-m->frame;
        count_interval(&m->run,dt,df);
        if (m->phase==TR_RUNNING) {
            count_interval(&m->trial,dt,df);
            if (m->trial.us>=TRIAL_US) m->phase=TR_DONE;
        }
    }
    if (m->phase==TR_ARMED) m->phase=TR_RUNNING;
    m->last=ts;
    m->frame=frame;
}
static inline void meter_break(struct display_meter* m) {
    m->last=0;
    if (m->phase==TR_RUNNING || m->phase==TR_ARMED) m->phase=TR_INTERRUPTED;
}
static inline void meter_arm(struct display_meter* m) {
    memset(&m->trial,0,sizeof m->trial);
    m->last=0;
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
int card_scale_mode(const char* path);
int lab_begin(const char* path,const char* context);
int lab_matches(int position,const char* loaded);
int lab_finish(const struct display_meter* meter,struct shader_report shader);
#ifdef __cplusplus
}
#endif
