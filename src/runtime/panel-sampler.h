// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_api.h"

struct panel_sampler {
    struct peel_metrics metrics;
    struct render_sample_v1 render;
    struct thermal_reader sensors;
    int (*read_core)(struct peel_metrics*);
    int (*read_render)(struct render_sample_v1*);
    int trial;
    double next,previous,thread;
};
static struct peel_metrics panel_read_core(struct panel_sampler* s) {
    struct peel_metrics core={.size=sizeof core};
    if(!s->read_core || s->read_core(&core) || core.size<sizeof core || core.version!=PEEL_METRICS_VERSION)
        core.version=0;
    return core;
}
static void panel_poll(struct panel_sampler* s,struct display_meter* m,pthread_mutex_t* lock,double t) {
    if(t<s->next)return;
    struct timespec stamp;
    if(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&stamp)) {
        double cpu=stamp.tv_sec+stamp.tv_nsec*1e-9;
        // Reset the window on pause. The thread clock excludes GPU and sleep time.
        if(s->next && s->previous>0 && t>s->previous && cpu>=s->thread) {
            m->sampled_us+=(uint64_t)((t-s->previous)*1e6);
            m->thread_us+=(uint64_t)((cpu-s->thread)*1e6);
        }
        s->previous=t;s->thread=cpu;
    }
    s->next=t+1;
    // No filesystem operations or calls into the core while holding the presenter lock.
    struct overlay_temps temps=overlay_temperatures(&s->sensors,"/sys/class/thermal",t);
    struct peel_metrics core=panel_read_core(s);
    struct render_sample_v1 render={.size=sizeof render};
    if(!s->read_render || s->read_render(&render))render.version=0;
    pthread_mutex_lock(lock);
    int running=m->phase==TR_RUNNING;
    for(int i=0;i<=running;i++) {
        struct panel_sample* p=i?&m->test_panels:&m->panels;
        panel_temperature(p,temps.cpu,temps.gpu);
        if(i && !s->trial)continue;
        if(core.version && s->metrics.version && core.shader_blocked_us>=s->metrics.shader_blocked_us &&
           core.bottom_checks>=s->metrics.bottom_checks && core.bottom_reused>=s->metrics.bottom_reused) {
            if(core.shader_skipped_draws>s->metrics.shader_skipped_draws)p->defects=1;
            ++p->core_samples;
            p->shader_us+=core.shader_blocked_us-s->metrics.shader_blocked_us;
            p->checks+=core.bottom_checks-s->metrics.bottom_checks;
            p->reused+=core.bottom_reused-s->metrics.bottom_reused;
        }
        panel_render_delta(p,&s->render,&render);
    }
    s->trial=running;
    pthread_mutex_unlock(lock);
    s->metrics=core;s->render=render;
}
