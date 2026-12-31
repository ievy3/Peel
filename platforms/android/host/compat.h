// SPDX-License-Identifier: GPL-3.0-or-later
// Included before every source file of the app. The calls below go to the virtual devices of this directory.
#pragma once
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include "kms.h"
#ifdef __cplusplus
extern "C" {
#endif
int peel_ioctl(int fd, unsigned long request, void *arg);
__attribute__((noreturn)) void peel_exit(int code);
void peel_crashed(int number); // tells the launcher which signal ends the program
int peel_execl(const char *path, const char *arg, ...);
FILE *peel_popen(const char *command, const char *mode);
int peel_main(int argc, char **argv);
// glibc functions that bionic does not have
typedef struct { ssize_t (*write)(void *, const char *, size_t); } cookie_io_functions_t;
FILE *fopencookie(void *cookie, const char *mode, cookie_io_functions_t io);
static inline void explicit_bzero(void *p, size_t n) {
    __builtin_memset(p, 0, n);
    __asm__ volatile("" : : "r"(p) : "memory");
}
#ifdef __cplusplus
}
#endif
#ifndef PEEL_HOST
#define ioctl(fd, request, arg) peel_ioctl(fd, (unsigned long)(request), (void *)(arg))
#define mmap kms_mmap
#define munmap kms_munmap
#define _exit peel_exit
#define execl peel_execl
#define popen peel_popen
#define pclose fclose
#define main peel_main
#endif
