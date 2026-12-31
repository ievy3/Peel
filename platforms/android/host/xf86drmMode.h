// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DRM_PLANE_TYPE_OVERLAY 0
#define DRM_PLANE_TYPE_PRIMARY 1
#define DRM_MODE_CONNECTED 1
typedef struct {
    uint32_t clock;
    uint16_t hdisplay, hsync_start, hsync_end, htotal, hskew;
    uint16_t vdisplay, vsync_start, vsync_end, vtotal, vscan;
    uint32_t vrefresh, flags, type;
    char name[32];
} drmModeModeInfo;
typedef struct {
    int count_fbs; uint32_t *fbs;
    int count_crtcs; uint32_t *crtcs;
    int count_connectors; uint32_t *connectors;
    int count_encoders; uint32_t *encoders;
    uint32_t min_width, max_width, min_height, max_height;
} drmModeRes;
typedef struct {
    uint32_t connector_id, encoder_id, connector_type, connector_type_id;
    int connection; uint32_t mmWidth, mmHeight; int subpixel;
    int count_modes; drmModeModeInfo *modes;
    int count_props; uint32_t *props; uint64_t *prop_values;
    int count_encoders; uint32_t *encoders;
} drmModeConnector;
typedef struct { uint32_t encoder_id, encoder_type, crtc_id, possible_crtcs, possible_clones; } drmModeEncoder;
typedef struct { uint32_t count_planes; uint32_t *planes; } drmModePlaneRes;
typedef struct {
    uint32_t count_formats; uint32_t *formats;
    uint32_t plane_id, crtc_id, fb_id, crtc_x, crtc_y, x, y, possible_crtcs, gamma_size;
} drmModePlane;
typedef struct { uint32_t count_props; uint32_t *props; uint64_t *prop_values; } drmModeObjectProperties;
typedef struct {
    uint32_t prop_id, flags; char name[32];
    int count_values; uint64_t *values;
    int count_enums; struct drm_mode_property_enum *enums;
    int count_blobs; uint32_t *blob_ids;
} drmModePropertyRes;
typedef struct _drmModeAtomicReq drmModeAtomicReq;

drmModeRes *drmModeGetResources(int fd);
void drmModeFreeResources(drmModeRes *p);
drmModeConnector *drmModeGetConnector(int fd, uint32_t id);
void drmModeFreeConnector(drmModeConnector *p);
const char *drmModeGetConnectorTypeName(uint32_t type);
drmModeEncoder *drmModeGetEncoder(int fd, uint32_t id);
void drmModeFreeEncoder(drmModeEncoder *p);
drmModePlaneRes *drmModeGetPlaneResources(int fd);
void drmModeFreePlaneResources(drmModePlaneRes *p);
drmModePlane *drmModeGetPlane(int fd, uint32_t id);
void drmModeFreePlane(drmModePlane *p);
drmModeObjectProperties *drmModeObjectGetProperties(int fd, uint32_t object, uint32_t type);
void drmModeFreeObjectProperties(drmModeObjectProperties *p);
drmModePropertyRes *drmModeGetProperty(int fd, uint32_t id);
void drmModeFreeProperty(drmModePropertyRes *p);
int drmModeCreatePropertyBlob(int fd, const void *data, size_t size, uint32_t *id);
int drmModeAddFB2(int fd, uint32_t w, uint32_t h, uint32_t format, const uint32_t handles[4],
                  const uint32_t pitches[4], const uint32_t offsets[4], uint32_t *fb, uint32_t flags);
int drmModeRmFB(int fd, uint32_t fb);
drmModeAtomicReq *drmModeAtomicAlloc(void);
drmModeAtomicReq *drmModeAtomicDuplicate(const drmModeAtomicReq *r);
void drmModeAtomicFree(drmModeAtomicReq *r);
int drmModeAtomicAddProperty(drmModeAtomicReq *r, uint32_t object, uint32_t property, uint64_t value);
int drmModeAtomicCommit(int fd, const drmModeAtomicReq *r, uint32_t flags, void *user);
#ifdef __cplusplus
}
#endif
