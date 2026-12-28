// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <link.h>

// Capture executable ranges in private tmpfs only. Leave the core's signal
// handling alone. The launcher can match a reported PC after process exit.
static int diagnostic_segment(struct dl_phdr_info *p,size_t size,void *file) {
    (void)size;
    const char *base=strrchr(p->dlpi_name,'/');
    base=base?base+1:p->dlpi_name;
    const char *name=!*base?"frontend":
        !strcmp(base,"azahar_libretro.so")?"core":
        !strcmp(base,"azahar_vulkan_libretro.so")?"vulkan":
        !strncmp(base,"libmali",7)?"mali":
        !strcmp(base,"libgallium-26.3.1.so")?"gallium":
        !strcmp(base,"libc.so.6")?"libc":
        !strcmp(base,"libEGL.so.1")?"egl":
        !strcmp(base,"libGLESv2.so.2")?"gles":NULL;
    if(!name)return 0;
    for(int i=0;i<p->dlpi_phnum;i++) {
        const ElfW(Phdr) *h=p->dlpi_phdr+i;
        if(h->p_type!=PT_LOAD || !(h->p_flags&PF_X) || !h->p_memsz)continue;
        unsigned long start=p->dlpi_addr+h->p_vaddr;
        fprintf((FILE*)file,"%s %lx %lx %lx\n",name,start,start+h->p_memsz,(unsigned long)p->dlpi_addr);
    }
    return 0;
}
static void diagnostic_modules(void) {
    const char *path=getenv("PEEL_RANGES");
    if(!path || strncmp(path,"/run/peel-range.",16) || strchr(path+16,'/'))return;
    int fd=open(path,O_WRONLY|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return;
    struct stat st;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode&077) || st.st_size) {
        close(fd);return;
    }
    FILE *out=fdopen(fd,"w");
    if(!out) {close(fd);return;}
    fprintf(out,"%ld\n",(long)getpid());
    dl_iterate_phdr(diagnostic_segment,out);
    fclose(out);
    fprintf(stderr,"[peel-run] pid=%ld\n",(long)getpid());
}

// One strong example per octant. Keep the old cardinal indices for old logs.
// No key history, touch coordinates or device identifiers.
enum { AXIS_DIRECTIONS=8 };
struct axis_example { int score,dirty,raw[2],cal[2],out[2],route; };
static struct axis_example axes_seen[2][AXIS_DIRECTIONS];
// Record only whether built-in priority actually changed the selected
// vector. A device count alone cannot tell us if two sources competed.
static int builtin_priority_seen;
static void diagnostic_axes(int tilted) {
    if(!diagnostic_enabled || have_auto || map_controls.wait_neutral)return;
    if(!tilted && builtin_priority_used && !builtin_priority_seen)builtin_priority_seen=1;
    for(int side=0;side<2;side++) {
        if(!side && tilted)continue;
        if(side && map_controls.right_disabled)continue;
        int a=2*side,x=before_cal[a],y=before_cal[a+1];
        int vertical=abs(y)>abs(x), major=abs(vertical?y:x), minor=abs(vertical?x:y);
        // A small right-stick deflection can already move the pointer.
        if(major<(side?4096:12288))continue;
        int diagonal=1000*minor>=414*major; // tan(22.5 degrees)
        int dir=diagonal?4+2*(y>0)+(x>0):2*vertical+((vertical?y:x)>0);
        int score=diagonal?minor:major-minor;
        struct axis_example *s=&axes_seen[side][dir];
        if(score<=s->score)continue;
        int route=side?(map_controls.config.target[1]==MAP_RIGHT?MAP_DPAD:MAP_RIGHT):map_controls.config.target[0];
        int ox=side?mapped.rx:mapped.x,oy=side?mapped.ry:mapped.y;
        if(route==MAP_DPAD) {
            ox=32767*(!!(mapped.buttons&128)-!!(mapped.buttons&64));
            oy=32767*(!!(mapped.buttons&32)-!!(mapped.buttons&16));
        }
        *s=(struct axis_example){score,1,{x,y},{stick[a],stick[a+1]},{ox,oy},route};
    }
}
static void diagnostic_flush_axes(void) {
    int reported=0;
    if(builtin_priority_seen==1) {
        say("Stick priority builtin_left");
        builtin_priority_seen=2;
    }
    for(int i=0;i<2;i++)for(int k=0;k<AXIS_DIRECTIONS;k++) {
        struct axis_example *s=&axes_seen[i][k];
        if(!s->dirty)continue;
        if(!reported) {
            int count=0;
            for(int p=0;p<n_pad;p++)
                if(st_rng[p][0].max>st_rng[p][0].min && st_rng[p][1].max>st_rng[p][1].min)count++;
            say("Stick inputs left=%d calibrated=%d",count,onboard_pad>=0 && st_calibrated[onboard_pad]);
            reported=1;
        }
        say("Axes %d %d %d %d %d %d %d %d %d",i,k,s->route,s->raw[0],s->raw[1],
            s->cal[0],s->cal[1],s->out[0],s->out[1]);
        s->dirty=0;
    }
}
struct run_window { double start; long frame; int fast; struct fps_meter meter; };
static void diagnostic_sample(struct run_window *w,double t,long frame,double hz,int fast,
                              struct panel_sampler *sampler,int finish) {
    if(!diagnostic_enabled)return;
    if(w->start && !finish && fast==w->fast && t-w->start<3)return;
    struct peel_metrics sample=panel_read_core(sampler);
    double seconds=t-w->start;
    fps_sample(&w->meter,t,frame,sample.version!=0,sample.game_frames);
    if(w->start && seconds>=0.5 && frame>w->frame && hz>0) {
        long available=-1;
        char line[128];
        FILE *f=fopen("/proc/meminfo","r");
        while(f && fgets(line,sizeof line,f))if(sscanf(line,"MemAvailable: %ld",&available)==1)break;
        if(f)fclose(f);
        struct overlay_temps temp=overlay_temperatures(&sampler->sensors,"/sys/class/thermal",t);
        double fps=(frame-w->frame)/seconds;
        say("Health fast=%d fps=%.1f speed=%.1f cpu=%d gpu=%d rss=%ld free=%ld game=%d",
            w->fast,fps,fps*100/hz,temp.cpu,temp.gpu,rss_kb()/1024,available<0?-1:available/1024,w->meter.game);
    }
    diagnostic_flush_axes();
    w->start=t; w->frame=frame; w->fast=fast;
}
