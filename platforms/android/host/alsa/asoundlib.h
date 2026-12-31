// SPDX-License-Identifier: GPL-3.0-or-later
// The part of the ALSA interface that Peel uses, on AAudio (audio.cpp). Always 48 kHz stereo S16.
#pragma once
#include <errno.h>
#include <stdlib.h>
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#ifndef ESTRPIPE
#define ESTRPIPE 86
#endif
typedef struct _snd_pcm snd_pcm_t;
typedef unsigned long snd_pcm_uframes_t;
typedef long snd_pcm_sframes_t;
typedef struct { snd_pcm_uframes_t buffer, period; } snd_pcm_hw_params_t;
typedef struct { snd_pcm_uframes_t start; } snd_pcm_sw_params_t;
enum { SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK = 1, SND_PCM_FORMAT_S16_LE = 2, SND_PCM_ACCESS_RW_INTERLEAVED = 3 };
#define snd_pcm_hw_params_alloca(p) do { *(p) = (snd_pcm_hw_params_t *)alloca(sizeof(snd_pcm_hw_params_t)); **(p) = (snd_pcm_hw_params_t){0, 0}; } while (0)
#define snd_pcm_sw_params_alloca(p) do { *(p) = (snd_pcm_sw_params_t *)alloca(sizeof(snd_pcm_sw_params_t)); **(p) = (snd_pcm_sw_params_t){0}; } while (0)
int snd_pcm_open(snd_pcm_t **pcm, const char *name, int stream, int mode);
int snd_pcm_close(snd_pcm_t *pcm);
int snd_pcm_set_params(snd_pcm_t *pcm, int format, int access, unsigned channels, unsigned rate, int resample, unsigned latency_us);
int snd_pcm_get_params(snd_pcm_t *pcm, snd_pcm_uframes_t *buffer, snd_pcm_uframes_t *period);
int snd_pcm_hw_params(snd_pcm_t *pcm, snd_pcm_hw_params_t *p);
int snd_pcm_hw_params_set_buffer_size_near(snd_pcm_t *pcm, snd_pcm_hw_params_t *p, snd_pcm_uframes_t *frames);
int snd_pcm_hw_params_set_period_size_near(snd_pcm_t *pcm, snd_pcm_hw_params_t *p, snd_pcm_uframes_t *frames, int *dir);
int snd_pcm_sw_params(snd_pcm_t *pcm, snd_pcm_sw_params_t *p);
int snd_pcm_prepare(snd_pcm_t *pcm);
int snd_pcm_drop(snd_pcm_t *pcm);
int snd_pcm_drain(snd_pcm_t *pcm);
int snd_pcm_recover(snd_pcm_t *pcm, int error, int silent);
int snd_pcm_wait(snd_pcm_t *pcm, int ms);
int snd_pcm_delay(snd_pcm_t *pcm, snd_pcm_sframes_t *frames);
snd_pcm_sframes_t snd_pcm_avail(snd_pcm_t *pcm);
snd_pcm_sframes_t snd_pcm_writei(snd_pcm_t *pcm, const void *data, snd_pcm_uframes_t frames);
static inline int snd_pcm_hw_params_any(snd_pcm_t *pcm, snd_pcm_hw_params_t *p) { (void)pcm; p->buffer = 8160; p->period = 480; return 0; }
static inline int snd_pcm_hw_params_set_access(snd_pcm_t *pcm, snd_pcm_hw_params_t *p, int v) { (void)pcm; (void)p; (void)v; return 0; }
static inline int snd_pcm_hw_params_set_format(snd_pcm_t *pcm, snd_pcm_hw_params_t *p, int v) { (void)pcm; (void)p; (void)v; return 0; }
static inline int snd_pcm_hw_params_set_channels(snd_pcm_t *pcm, snd_pcm_hw_params_t *p, unsigned v) { (void)pcm; (void)p; return v == 2 ? 0 : -EINVAL; }
static inline int snd_pcm_hw_params_set_rate_near(snd_pcm_t *pcm, snd_pcm_hw_params_t *p, unsigned *v, int *dir) { (void)pcm; (void)p; (void)dir; *v = 48000; return 0; }
static inline int snd_pcm_sw_params_current(snd_pcm_t *pcm, snd_pcm_sw_params_t *p) { (void)pcm; p->start = 1; return 0; }
static inline int snd_pcm_sw_params_set_start_threshold(snd_pcm_t *pcm, snd_pcm_sw_params_t *p, snd_pcm_uframes_t v) { (void)pcm; p->start = v; return 0; }
static inline int snd_config_update_free_global(void) { return 0; }
#ifdef __cplusplus
}
#endif
