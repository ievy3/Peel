// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <sys/statvfs.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

// This monitor only requests a checkpoint. run-peel retains sole control
// of low-memory termination. All thresholds here use MemAvailable in KiB.
enum {
    RESCUE_MIN = 88 * 1024, RESCUE_LOW = 112 * 1024,
    RESCUE_WARMUP = 60, RESCUE_DURATION = 3, RESCUE_RETRIES = 2,
    RESCUE_INTERVAL = 15 * 60, RESCUE_WINDOW = 60 * 60, RESCUE_LIMIT = 3
};
struct rescue_watch {
    double next, low_since, completed[RESCUE_LIMIT];
    int retries, oldest;
};

// MemAvailable includes free pages of the contiguous graphics reserve. Kernel
// allocations cannot use those, and the system can stall or kill a program while
// MemAvailable still looks sufficient. Report that part separately.
static long rescue_meminfo(FILE *f,long *reserve) {
    long available=0;
    char line[128];
    *reserve=0;
    while(fgets(line,sizeof line,f))
        if(sscanf(line,"MemAvailable: %ld",&available)!=1 && sscanf(line,"CmaFree: %ld",reserve)==1)break;
    return available;
}
static long rescue_memory(long *reserve) {
    FILE *f=fopen("/proc/meminfo","r");
    *reserve=0;
    if(!f)return 0;
    long available=rescue_meminfo(f,reserve);
    fclose(f);
    return available;
}
static long rescue_available(void) { long reserve; return rescue_memory(&reserve); }

static int rescue_pressure(struct rescue_watch *w,long kb,long reserve,double t,double played) {
    if(t<w->next)return 0;
    // Do not count a menu, blocked frame or missed sample as sustained pressure.
    if(t>w->next+0.5)w->low_since=0;
    w->next=t+0.5;
    if(played<RESCUE_WARMUP || kb<RESCUE_MIN || kb-reserve>RESCUE_LOW) {
        w->low_since=0;
        return 0;
    }
    if(!w->low_since)w->low_since=t;
    if(t-w->low_since<RESCUE_DURATION)return 0;
    w->low_since=0;
    return 1;
}

static void rescue_result(struct rescue_watch *w,int rc,double t) {
    // A busy core did not write. Require a fresh pressure sample sequence.
    if(rc==SLOT_BUSY && w->retries<RESCUE_RETRIES) {
        ++w->retries;
        w->next=t+0.5;
        return;
    }
    // Count failed writes too. The oldest of the last three completions
    // bounds a rolling hour without requiring a return to high memory.
    w->retries=0;
    w->completed[w->oldest]=t;
    w->oldest=(w->oldest+1)%RESCUE_LIMIT;
    w->next=t+RESCUE_INTERVAL;
    double oldest=w->completed[w->oldest];
    if(oldest && oldest+RESCUE_WINDOW>w->next)w->next=oldest+RESCUE_WINDOW;
}

// Called on the emulation thread between frames. Reuse the core's
// streaming, fsync + rename path. No framebuffer copy or thumbnail.
// With begin, storage and the rename finish while the game runs on.
typedef int (*state_begin)(const char*,const char*);
static int rescue_write(slot_io io,state_begin begin,const struct slot_info *target) {
    struct statvfs fs;
    struct stat dir;
    if(!io || !target->dir[0] ||
       (mkdir(target->dir,0755) && errno!=EEXIST) ||
       lstat(target->dir,&dir) || !S_ISDIR(dir.st_mode) ||
       statvfs(target->dir,&fs) || !fs.f_frsize)return 6;
    // Leave room for a temporary stream alongside the last complete one.
    const uint64_t floor=64ULL*1024*1024;
    uint64_t needed=(target->bytes>floor?target->bytes:floor)+16ULL*1024*1024;
    if(fs.f_bavail < (needed+fs.f_frsize-1)/fs.f_frsize)return 4;
#ifdef __GLIBC__
    malloc_trim(0);
#endif
    if(quit_req || rescue_available()<RESCUE_MIN)return SLOT_BUSY;
    return begin ? begin(target->dir,game_path) : io(target->dir,game_path,0);
}
