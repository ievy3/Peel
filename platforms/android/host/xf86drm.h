// SPDX-License-Identifier: GPL-3.0-or-later
// The part of the libdrm interface that Peel uses, implemented in kms.cpp.
#pragma once
#include <stdint.h>
#include <drm/drm.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DRM_CLIENT_CAP_UNIVERSAL_PLANES 2
#define DRM_CLIENT_CAP_ATOMIC 3
typedef struct {
    int version;
    void (*vblank_handler)(int, unsigned, unsigned, unsigned, void *);
    void (*page_flip_handler)(int, unsigned, unsigned, unsigned, void *);
    void (*page_flip_handler2)(int, unsigned, unsigned, unsigned, unsigned, void *);
} drmEventContext;
int drmHandleEvent(int fd, drmEventContext *context);
int drmIoctl(int fd, unsigned long request, void *arg);
int drmSetMaster(int fd);
int drmDropMaster(int fd);
int drmSetClientCap(int fd, uint64_t cap, uint64_t value);
int drmPrimeHandleToFD(int fd, uint32_t handle, uint32_t flags, int *prime);
#ifdef __cplusplus
}
#endif
