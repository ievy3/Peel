// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

// say() writes complete lines to a line-buffered file. Never stall a frame
// waiting for the SD card, or let slow writes create a queue of workers.
static int checkpoint_busy;
static int checkpoint_fd;
static void* flush_checkpoint(void* unused) {
    (void)unused;
    fdatasync(checkpoint_fd);
    close(checkpoint_fd);
    __atomic_store_n(&checkpoint_busy,0,__ATOMIC_RELEASE);
    return NULL;
}
static void checkpoint_log(FILE* stream) {
    if (!stream || stream==stderr || __atomic_exchange_n(&checkpoint_busy,1,__ATOMIC_ACQUIRE)) return;
    checkpoint_fd=dup(fileno(stream));
    if (checkpoint_fd>=0) {
        pthread_t worker;
        if (!pthread_create(&worker,NULL,flush_checkpoint,NULL)) {
            pthread_detach(worker);
            return;
        }
        close(checkpoint_fd);
    }
    __atomic_store_n(&checkpoint_busy,0,__ATOMIC_RELEASE);
}
