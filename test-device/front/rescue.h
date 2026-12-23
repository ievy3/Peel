// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <sys/statvfs.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

// This monitor only requests a checkpoint. run-peel retains sole control
// of low-memory termination. All thresholds here use MemAvailable in KiB.
enum {
    RESCUE_LOW = 144 * 1024, RESCUE_URGENT = 112 * 1024,
    RESCUE_MIN = 88 * 1024, RESCUE_RECOVERED = 192 * 1024,
    RESCUE_FAST = 128 * 1024, RESCUE_RETRIES = 2,
    RESCUE_RECOVERY_SAMPLES = 30, RESCUE_SUCCESS_SAMPLES = 120
};
struct rescue_watch {
    double next, cooldown;
    int low, healthy, disarmed, retries, recovery_samples;
};

static long rescue_available(void) {
    FILE *f=fopen("/proc/meminfo","r");
    long available=0;
    if(f) {
        char line[128];
        while(fgets(line,sizeof line,f))
            if(sscanf(line,"MemAvailable: %ld",&available)==1)break;
        fclose(f);
    }
    return available;
}

static int rescue_pressure(struct rescue_watch *w,long kb,double t) {
    // A pause or blocked frame breaks the sequence of samples.
    if(t>w->next+1.0)w->low=w->healthy=0;
    w->next=t+0.5;
    if(w->disarmed) {
        // Repeated dips must not stall gameplay or churn the SD card.
        if(kb<RESCUE_RECOVERED)w->healthy=0;
        else if(w->healthy<w->recovery_samples)++w->healthy;
        if(w->healthy==w->recovery_samples && t>=w->cooldown) {
            w->disarmed=w->healthy=w->retries=0;
        }
        return 0;
    }
    if(kb<=0 || kb>RESCUE_LOW || kb<RESCUE_MIN) {
        w->low=0;
        return 0;
    }
    // Filter transient loading peaks. Count earlier low readings toward a
    // faster response if available memory keeps falling.
    ++w->low;
    if(kb>RESCUE_URGENT && w->low<(kb<=RESCUE_FAST ? 3 : 6))return 0;
    w->low=0;
    return 1;
}

static void rescue_result(struct rescue_watch *w,int rc,double t) {
    if(rc==SLOT_BUSY && w->retries<RESCUE_RETRIES) {
        ++w->retries;
        w->next=t+0.5;
        return;
    }
    w->disarmed=1;
    // A failed attempt provides no new fallback. Keep the shorter retry
    // window for failures, including exhausted busy retries.
    w->cooldown=t+(rc ? 120 : 300);
    w->recovery_samples=rc ? RESCUE_RECOVERY_SAMPLES : RESCUE_SUCCESS_SAMPLES;
}

// Called on the emulation thread between frames. Reuse the core's
// streaming, fsync + rename path. No framebuffer copy or thumbnail.
static int rescue_write(slot_io io,const struct slot_info *target) {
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
    return io(target->dir,game_path,0);
}
