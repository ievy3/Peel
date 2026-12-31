// SPDX-License-Identifier: GPL-3.0-or-later
// Two virtual panels behind the KMS calls that Peel uses. One compositor thread draws both into the
// window of the Activity, at the places the app chose for them.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct ANativeWindow;
struct _drmModeAtomicReq;
struct kms_rect { int x, y, w, h; };
// A layout for the game and one for full-panel pages (library, pause menu, keyboard).
// A game screen keeps its shape inside its rectangle. second is one more picture of game screen `which`.
// The upper page may be higher or wider than 4:3, which the library fills. touch: no buttons are at hand.
// two: the panels are in two windows, the lower one in window 1. A game may have them the other way round (turned).
struct kms_layout { struct kms_rect game[2], page[2], second; int which, two, turned, touch; };

void kms_setup(int panel_w, int panel_h, double hz);   // hz of the display, before kms_open
void kms_window(int which, struct ANativeWindow *window); // NULL returns once the old window is no longer used
void kms_set_layout(const struct kms_layout *layout);
int kms_open(void);
uint32_t kms_primary(uint32_t crtc);
void kms_fence(uint32_t fb);                            // on the GL thread that has drawn into fb
void kms_page(struct _drmModeAtomicReq *r, int panel, uint32_t fb, int w, int h); // fb covers the panel
void kms_static_pages(void);                            // nobody draws into a buffer that is on screen
int kms_touch(int window, int begin, double x, double y, float *px, float *py); // window to lower panel, 0..1. 0: a new touch beside it
int kms_touch_upper(int window, double x, double y, float *px, float *py); // the same for the upper page
int kms_upper(int *w, int *h);                          // the upper page in pixels of the panels. 1: only touch
void *kms_mmap(void *a, size_t length, int prot, int flags, int fd, off_t offset);
int kms_munmap(void *p, size_t length);
struct dma_buf_sync;
int kms_dma_sync(int fd, const struct dma_buf_sync *sync); // before the CPU reads a shared buffer
#ifdef __cplusplus
}
void driver_picture(); // a picture drawn with Vulkan is on its way to the display
void page_shown(bool on); // a page has taken the place of the game, or the other way round
void driver_left();    // the game ends in order
#endif
