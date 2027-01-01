// SPDX-License-Identifier: GPL-3.0-or-later
// Wait for a GPU fence. A device short of memory, or a driver that resets the
// GPU, can take longer than one step. Each late step is reported, and only the
// last one or a broken fence is a failure.
#pragma once
#include <errno.h>
#include <poll.h>
#include <stdint.h>
#include <sys/ioctl.h>
#include <linux/sync_file.h>
struct fence_wait { int result,revents,steps; };
static inline int fence_wait(int fd,int step_ms,int steps,void (*late)(int step),struct fence_wait *w) {
    struct pollfd p={fd,POLLIN,0};
    *w=(struct fence_wait){0};
    while(w->steps<steps) {
        p.revents=0;
        do w->result=poll(&p,1,step_ms); while(w->result<0 && errno==EINTR);
        w->revents=p.revents;
        if(w->result<0) return 0;
        if(w->result>0) return (p.revents&POLLIN) && !(p.revents&(POLLERR|POLLNVAL|POLLHUP));
        if(late) late(++w->steps); else ++w->steps;
    }
    return 0;
}
// When the GPU finished the work behind a fence (CLOCK_MONOTONIC seconds). 0: not finished, or no fence.
static inline double fence_time(int fd) {
    struct sync_fence_info part[8]={{{0}}};
    struct sync_file_info all={.num_fences=8,.sync_fence_info=(uintptr_t)part};
    uint64_t last=0;
    if(fd<0 || ioctl(fd,SYNC_IOC_FILE_INFO,&all) || all.status!=1) return 0;
    for(unsigned i=0;i<all.num_fences && i<8;i++) if(part[i].timestamp_ns>last) last=part[i].timestamp_ns;
    return last*1e-9;
}
