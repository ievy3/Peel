// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// The log lies on the SD card, where even a short write can block for seconds. Whoever logs only
// fills this queue. One thread writes it out, so neither a frame nor a game thread waits for the card.
enum { LOG_QUEUE_BYTES=128*1024 };
static struct {
    pthread_mutex_t lock;
    pthread_cond_t wake, empty;
    char bytes[LOG_QUEUE_BYTES];
    size_t head, used;
    unsigned long lost;
    int fd, sync;
} log_queue = {.lock=PTHREAD_MUTEX_INITIALIZER,.fd=-1};

static int log_put(const char* p,size_t n) {
    while (n) {
        ssize_t done=write(log_queue.fd,p,n);
        if (done<0 && errno==EINTR) continue;
        if (done<=0) return 0;
        p+=done;
        n-=(size_t)done;
    }
    return 1;
}
static void* log_writer(void* unused) {
    (void)unused;
    pthread_mutex_lock(&log_queue.lock);
    for (;;) {
        while (!log_queue.used && !log_queue.sync) pthread_cond_wait(&log_queue.wake,&log_queue.lock);
        size_t n=log_queue.used, tail=LOG_QUEUE_BYTES-log_queue.head;
        if (n>tail) n=tail;
        const char* from=log_queue.bytes+log_queue.head;
        unsigned long lost=log_queue.lost;
        const int sync=!n;
        pthread_mutex_unlock(&log_queue.lock);
        // The bytes stay in the queue until they are out, for log_crashed().
        if (sync) fdatasync(log_queue.fd);
        else log_put(from,n);
        if (!sync && lost && from[n-1]=='\n') {
            char line[64];
            log_put(line,(size_t)snprintf(line,sizeof line,"[peel] %lu log lines dropped\n",lost));
        } else lost=0;
        pthread_mutex_lock(&log_queue.lock);
        if (sync) { log_queue.sync=0; continue; }
        log_queue.head=(log_queue.head+n)%LOG_QUEUE_BYTES;
        log_queue.used-=n;
        log_queue.lost-=lost;
        if (!log_queue.used) pthread_cond_broadcast(&log_queue.empty);
    }
    return NULL;
}
static ssize_t log_take(void* unused,const char* p,size_t n) {
    (void)unused;
    pthread_mutex_lock(&log_queue.lock);
    if (n>LOG_QUEUE_BYTES-log_queue.used) log_queue.lost++;
    else {
        size_t at=(log_queue.head+log_queue.used)%LOG_QUEUE_BYTES, first=LOG_QUEUE_BYTES-at;
        if (first>n) first=n;
        memcpy(log_queue.bytes+at,p,first);
        memcpy(log_queue.bytes,p+first,n-first);
        log_queue.used+=n;
        pthread_cond_signal(&log_queue.wake);
    }
    pthread_mutex_unlock(&log_queue.lock);
    return (ssize_t)n;
}
static struct sigaction log_before[NSIG];
// The last lines tell why it crashed. No lock: the thread that crashed may hold it.
static void log_crashed(int number) {
    // Another handler set since then may have called this one, so SA_RESETHAND is not enough to end here.
    sigaction(number,&log_before[number],NULL);
    size_t n=log_queue.used, tail=LOG_QUEUE_BYTES-log_queue.head;
    if (n<=LOG_QUEUE_BYTES && log_put(log_queue.bytes+log_queue.head,n<tail?n:tail) && n>tail)
        log_put(log_queue.bytes,n-tail);
#ifdef PEEL_CRASHED
    PEEL_CRASHED(number);
#endif
    raise(number);
}
// Waits until what was logged so far has gone to the card, at most this long
static void log_drain(FILE* stream,int ms) {
    if (stream) fflush(stream);
    if (log_queue.fd<0) return;
    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC,&end);
    end.tv_sec+=ms/1000;
    end.tv_nsec+=ms%1000*1000000L;
    if (end.tv_nsec>=1000000000L) { end.tv_nsec-=1000000000L; end.tv_sec++; }
    pthread_mutex_lock(&log_queue.lock);
    while (log_queue.used && !pthread_cond_timedwait(&log_queue.empty,&log_queue.lock,&end)) {}
    pthread_mutex_unlock(&log_queue.lock);
}
static FILE* log_open(const char* path) {
    FILE* plain=fopen(path,"we");
    if (!plain) return NULL;
    pthread_condattr_t clock;
    pthread_condattr_init(&clock);
    pthread_condattr_setclock(&clock,CLOCK_MONOTONIC);
    pthread_cond_init(&log_queue.wake,NULL);
    pthread_cond_init(&log_queue.empty,&clock);
    pthread_condattr_destroy(&clock);
    FILE* queued=fopencookie(NULL,"w",(cookie_io_functions_t){.write=log_take});
    int fd=queued?dup(fileno(plain)):-1;
    pthread_t writer;
    log_queue.fd=fd;
    if (fd<0 || pthread_create(&writer,NULL,log_writer,NULL)) {
        log_queue.fd=-1;
        if (fd>=0) close(fd);
        if (queued) fclose(queued);
        return plain;
    }
    pthread_detach(writer);
    fclose(plain);
    struct sigaction crash={.sa_handler=log_crashed,.sa_flags=(int)SA_RESETHAND};
    static const int numbers[]={SIGSEGV,SIGBUS,SIGILL,SIGFPE,SIGABRT};
    for (size_t i=0;i<sizeof numbers/sizeof *numbers;i++) sigaction(numbers[i],&crash,&log_before[numbers[i]]);
    return queued;
}
static void checkpoint_log(void) {
    if (log_queue.fd<0) return;
    pthread_mutex_lock(&log_queue.lock);
    log_queue.sync=1;
    pthread_cond_signal(&log_queue.wake);
    pthread_mutex_unlock(&log_queue.lock);
}
