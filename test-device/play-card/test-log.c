// SPDX-License-Identifier: GPL-3.0-or-later
// The log queue: a card that blocks holds up nobody, lines are written or counted as dropped,
// and the last lines before a crash still arrive.
#define _GNU_SOURCE
#undef NDEBUG
#include "log-checkpoint.h"
#include <assert.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>

enum { LINES=20000 };
static double seconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return (double)t.tv_sec+(double)t.tv_nsec*1e-9;
}
int main(int argc,char** argv) {
    assert(argc==2);
    assert(!mkfifo(argv[1],0600));
    pid_t child=fork();
    if (!child) {
        // The FIFO is the card: it opens and then takes nothing for a second
        FILE* log=log_open(argv[1]);
        assert(log && log_queue.fd>=0);
        setvbuf(log,NULL,_IOLBF,0);
        double began=seconds();
        for (int i=0;i<LINES;i++) fprintf(log,"line %d\n",i);
        assert(seconds()-began<0.5);
        checkpoint_log();
        began=seconds();
        log_drain(log,100);
        assert(seconds()-began>=0.09 && seconds()-began<0.5);
        log_drain(log,5000);
        fprintf(log,"last words\n");
        if (fork()) { int status; wait(&status); _exit(0); }
        // A child has the queue but no writer, as if it crashed before the writer ran
        fprintf(log,"crash\n");
        abort();
    }
    FILE* card=fopen(argv[1],"r");
    assert(card);
    sleep(1);
    char line[128];
    int next=0;
    unsigned long dropped=0,part,words=0,crash=0;
    while (fgets(line,sizeof line,card)) {
        int number;
        if (sscanf(line,"line %d",&number)==1) { assert(number>=next); words++; next=number+1; }
        else if (sscanf(line,"[peel] %lu log lines dropped",&part)==1) dropped+=part;
        else if (!strcmp(line,"crash\n")) crash++;
        else assert(!strcmp(line,"last words\n"));
    }
    int status;
    assert(waitpid(child,&status,0)==child && !status);
    assert(dropped && words+dropped==LINES && crash==1);
    printf("PASS log queue, %lu lines written and %lu dropped behind a blocked card\n",words,dropped);
}
