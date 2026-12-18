// Peel recorder: a small AVI writer (Motion JPEG video + 16-bit stereo PCM audio).
// Licensed under GPLv2 or any later version.
//
// One file holds up to REC_AVI_LIMIT bytes (classic AVI with an idx1 index, which every
// common player reads); the caller opens the next part when avi_full() says so.
// Headers are written with fixed offsets and patched on close.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifndef REC_AVI_LIMIT
#define REC_AVI_LIMIT 1900000000u   // stay well below the 2 GiB limit of a classic AVI
#endif

struct avi_idx { char id[4]; uint32_t flags, off, size; };
struct avi {
    FILE *f;
    int w, h, fps, rate;
    uint32_t frames, audio_bytes, max_chunk, pos;   // pos = bytes written so far
    struct avi_idx *idx; size_t nidx, cap;
};

static void avi_u32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void avi_u16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

// Byte offsets inside the fixed header, patched on close.
enum {
    AVI_RIFF_SIZE = 4,
    AVI_AVIH = 32,                 // start of the MainAVIHeader payload
    AVI_STRH_V = 108,              // video stream header payload
    AVI_STRF_V = 172,
    AVI_STRH_A = 232,
    AVI_STRF_A = 296,
    AVI_MOVI_LIST = 314,           // "LIST" of the movi list
    AVI_HEADER = 326,              // first chunk starts here
};

static int avi_open(struct avi *a, const char *path, int w, int h, int fps, int rate) {
    memset(a, 0, sizeof *a);
    a->f = fopen(path, "wbx");
    if (!a->f) return -1;
    setvbuf(a->f, NULL, _IOFBF, 256 * 1024);
    a->w = w; a->h = h; a->fps = fps; a->rate = rate;
    uint8_t hd[AVI_HEADER]; memset(hd, 0, sizeof hd);
    memcpy(hd, "RIFF", 4); memcpy(hd + 8, "AVI ", 4);
    memcpy(hd + 12, "LIST", 4); avi_u32(hd + 16, AVI_MOVI_LIST - 20); memcpy(hd + 20, "hdrl", 4);
    memcpy(hd + 24, "avih", 4); avi_u32(hd + 28, 56);
    uint8_t *m = hd + AVI_AVIH;
    avi_u32(m + 0, 1000000 / fps);                  // microseconds per frame
    avi_u32(m + 12, 0x10);                          // AVIF_HASINDEX
    avi_u32(m + 24, 2);                             // streams
    avi_u32(m + 32, w); avi_u32(m + 36, h);
    // video stream list
    memcpy(hd + 88, "LIST", 4); avi_u32(hd + 92, 116); memcpy(hd + 96, "strl", 4);
    memcpy(hd + 100, "strh", 4); avi_u32(hd + 104, 56);
    uint8_t *v = hd + AVI_STRH_V;
    memcpy(v, "vids", 4); memcpy(v + 4, "MJPG", 4);
    avi_u32(v + 20, 1); avi_u32(v + 24, fps);       // scale, rate
    avi_u32(v + 40, (uint32_t)-1);                  // quality: default
    avi_u16(v + 52, w); avi_u16(v + 54, h);         // rcFrame right, bottom
    memcpy(hd + 164, "strf", 4); avi_u32(hd + 168, 40);
    uint8_t *bi = hd + AVI_STRF_V;
    avi_u32(bi, 40); avi_u32(bi + 4, w); avi_u32(bi + 8, h);
    avi_u16(bi + 12, 1); avi_u16(bi + 14, 24); memcpy(bi + 16, "MJPG", 4);
    avi_u32(bi + 20, w * h * 3);
    // audio stream list
    memcpy(hd + 212, "LIST", 4); avi_u32(hd + 216, 94); memcpy(hd + 220, "strl", 4);
    memcpy(hd + 224, "strh", 4); avi_u32(hd + 228, 56);
    uint8_t *s = hd + AVI_STRH_A;
    memcpy(s, "auds", 4);
    avi_u32(s + 20, 4); avi_u32(s + 24, rate * 4);  // scale = block align, rate = bytes per second
    avi_u32(s + 40, (uint32_t)-1); avi_u32(s + 44, 4);   // quality, sample size = block align
    memcpy(hd + 288, "strf", 4); avi_u32(hd + 292, 18);
    uint8_t *wf = hd + AVI_STRF_A;
    avi_u16(wf, 1); avi_u16(wf + 2, 2); avi_u32(wf + 4, rate); avi_u32(wf + 8, rate * 4);
    avi_u16(wf + 12, 4); avi_u16(wf + 14, 16); avi_u16(wf + 16, 0);
    memcpy(hd + AVI_MOVI_LIST, "LIST", 4); memcpy(hd + AVI_MOVI_LIST + 8, "movi", 4);
    if (fwrite(hd, 1, sizeof hd, a->f) != sizeof hd) { fclose(a->f); a->f = NULL; return -1; }
    a->pos = sizeof hd;
    return 0;
}

static int avi_full(const struct avi *a, size_t next) {
    return a->pos + next + 8 + (a->nidx + 2) * 16 + 64 > REC_AVI_LIMIT;
}

// id: "00dc" video, "01wb" audio. size 0 video chunk = repeat the previous picture.
static int avi_chunk(struct avi *a, const char *id, const void *data, uint32_t size, int key) {
    if (a->nidx == a->cap) {
        size_t cap = a->cap ? a->cap * 2 : 4096;
        void *n = realloc(a->idx, cap * sizeof *a->idx);
        if (!n) return -1;
        a->idx = n; a->cap = cap;
    }
    struct avi_idx *e = &a->idx[a->nidx++];
    memcpy(e->id, id, 4); e->flags = key ? 0x10 : 0;      // AVIIF_KEYFRAME
    e->off = a->pos - (AVI_MOVI_LIST + 8); e->size = size;
    uint8_t ch[8]; memcpy(ch, id, 4); avi_u32(ch + 4, size);
    static const uint8_t pad = 0;
    if (fwrite(ch, 1, 8, a->f) != 8 || (size && fwrite(data, 1, size, a->f) != size) ||
        ((size & 1) && fwrite(&pad, 1, 1, a->f) != 1)) return -1;
    a->pos += 8 + size + (size & 1);
    if (size > a->max_chunk) a->max_chunk = size;
    if (id[2] == 'd') a->frames++; else a->audio_bytes += size;
    return 0;
}

static int avi_close(struct avi *a) {
    if (!a->f) return -1;
    int bad = 0;
    uint32_t movi_end = a->pos;
    uint8_t ch[8]; memcpy(ch, "idx1", 4); avi_u32(ch + 4, (uint32_t)(a->nidx * 16));
    bad |= fwrite(ch, 1, 8, a->f) != 8;
    for (size_t i = 0; i < a->nidx; i++) {
        uint8_t e[16]; memcpy(e, a->idx[i].id, 4);
        avi_u32(e + 4, a->idx[i].flags); avi_u32(e + 8, a->idx[i].off); avi_u32(e + 12, a->idx[i].size);
        bad |= fwrite(e, 1, 16, a->f) != 16;
    }
    uint32_t end = movi_end + 8 + (uint32_t)a->nidx * 16;
    uint8_t b[4];
    #define AVI_PATCH(at, val) do { avi_u32(b, (val)); bad |= fseek(a->f, (at), SEEK_SET) != 0 || fwrite(b, 1, 4, a->f) != 4; } while (0)
    AVI_PATCH(AVI_RIFF_SIZE, end - 8);
    AVI_PATCH(AVI_AVIH + 4, (uint32_t)(a->max_chunk * (uint64_t)a->fps + a->rate * 4));   // max bytes/s
    AVI_PATCH(AVI_AVIH + 16, a->frames);
    AVI_PATCH(AVI_AVIH + 28, a->max_chunk + 8);
    AVI_PATCH(AVI_STRH_V + 32, a->frames);
    AVI_PATCH(AVI_STRH_V + 36, a->max_chunk + 8);
    AVI_PATCH(AVI_STRH_A + 32, a->audio_bytes / 4);
    AVI_PATCH(AVI_MOVI_LIST + 4, movi_end - (AVI_MOVI_LIST + 8));
    #undef AVI_PATCH
    bad |= fflush(a->f) != 0;
    bad |= fsync(fileno(a->f)) != 0;
    bad |= fclose(a->f) != 0;
    a->f = NULL;
    free(a->idx); a->idx = NULL; a->nidx = a->cap = 0;
    return bad ? -1 : 0;
}
