// PC test of the AVI writer when a recording does not end normally: a killed process or a
// power cut (the file is read while still open, before any close), and a full disk
// (simulated with a file size limit, which fails writes the same way).
// Build: cc -O2 -std=gnu11 -Wall -Wextra test-rec-avi.c -o test-rec-avi
// Run:   ./test-rec-avi <scratch directory>
#define _GNU_SOURCE
#include <signal.h>
#include <sys/resource.h>
#include "rec-avi.h"

static uint32_t u32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// Walk the file the way a player does. Returns the number of video chunks, or -1.
static long check(const char *path, int want_index, uint32_t *frames_in_header) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); return -1; }
    fseek(f, 0, SEEK_END); long size = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(size);
    if (fread(d, 1, size, f) != (size_t)size) { fclose(f); return -1; }
    fclose(f);
    if (size < AVI_HEADER || memcmp(d, "RIFF", 4) || memcmp(d + AVI_MOVI_LIST + 8, "movi", 4)) { fprintf(stderr, "no header\n"); return -1; }
    uint32_t riff = u32(d + AVI_RIFF_SIZE) + 8, movi_end = u32(d + AVI_MOVI_LIST + 4) + AVI_MOVI_LIST + 8;
    if (riff > (uint32_t)size || movi_end > riff || movi_end < AVI_HEADER) { fprintf(stderr, "sizes riff=%u movi_end=%u file=%ld\n", riff, movi_end, size); return -1; }
    long video = 0; uint32_t at = AVI_HEADER;
    while (at < movi_end) {
        if (at + 8 > movi_end) { fprintf(stderr, "broken chunk header at %u\n", at); return -1; }
        uint32_t n = u32(d + at + 4);
        if (memcmp(d + at, "00dc", 4) && memcmp(d + at, "01wb", 4)) { fprintf(stderr, "unknown chunk at %u\n", at); return -1; }
        if (d[at + 2] == 'd') video++;
        at += 8 + n + (n & 1);
    }
    if (at != movi_end) { fprintf(stderr, "movi list ends inside a chunk\n"); return -1; }
    int indexed = (u32(d + AVI_AVIH + 12) & 0x10) != 0;
    if (indexed != want_index) { fprintf(stderr, "index flag %d\n", indexed); return -1; }
    if (indexed && (riff != (uint32_t)size || memcmp(d + movi_end, "idx1", 4))) { fprintf(stderr, "index missing\n"); return -1; }
    if (!indexed && riff != movi_end) { fprintf(stderr, "data after the movi list\n"); return -1; }
    *frames_in_header = u32(d + AVI_AVIH + 16);
    if (*frames_in_header != (uint32_t)video || u32(d + AVI_STRH_V + 32) != (uint32_t)video) { fprintf(stderr, "frame count %u, found %ld\n", *frames_in_header, video); return -1; }
    free(d);
    return video;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    (void)avi_full;
    char path[600]; static uint8_t picture[20001]; static int16_t sound[1600 * 2];
    memset(picture, 0x5a, sizeof picture);
    struct avi a; uint32_t frames;

    // 1. Killed while recording: only what a checkpoint covered counts, and it must have valid boundaries.
    snprintf(path, sizeof path, "%s/killed.avi", argv[1]); unlink(path);
    if (avi_open(&a, path, 400, 480, 30, 48000)) return 1;
    for (int i = 0; i < 700; i++)
        if (avi_chunk(&a, "00dc", picture, sizeof picture, 1) || avi_chunk(&a, "01wb", sound, sizeof sound, 1)) return 1;
    long seen = check(path, 0, &frames);
    printf("killed: %ld of 700 complete video chunks\n", seen);
    if (seen < 700 - AVI_CHECKPOINT || seen > 700) return 1;
    // ...and a normal close afterwards gives the complete, indexed file.
    if (avi_close(&a) || check(path, 1, &frames) != 700) return 1;
    puts("closed: 700 pictures with index");

    // 2. Disk full in the middle of a chunk.
    signal(SIGXFSZ, SIG_IGN);
    struct rlimit old, cap; getrlimit(RLIMIT_FSIZE, &old);
    cap = old; cap.rlim_cur = 1000000;
    snprintf(path, sizeof path, "%s/full.avi", argv[1]); unlink(path);
    if (avi_open(&a, path, 400, 480, 30, 48000)) return 1;
    setrlimit(RLIMIT_FSIZE, &cap);
    int wrote = 0, failed = 0;
    for (int i = 0; i < 700 && !failed; i++) {
        failed = avi_chunk(&a, "00dc", picture, sizeof picture, 1) || avi_chunk(&a, "01wb", sound, sizeof sound, 1);
        if (!failed) wrote++;
    }
    int rc = avi_close(&a);
    setrlimit(RLIMIT_FSIZE, &old);
    seen = check(path, 0, &frames);
    printf("full: write failed after %d pictures, close=%d, %ld complete video chunks\n", wrote, rc, seen);
    if (!failed || rc != -1 || seen < 30 || seen > wrote + 1) return 1;

    // 3. Disk full exactly while the index is written: every video chunk stays intact.
    snprintf(path, sizeof path, "%s/full-index.avi", argv[1]); unlink(path);
    if (avi_open(&a, path, 400, 480, 30, 48000)) return 1;
    for (int i = 0; i < 40; i++) if (avi_chunk(&a, "00dc", picture, sizeof picture, 1)) return 1;
    cap.rlim_cur = a.pos + 100;
    if (fflush(a.f)) return 1;
    setrlimit(RLIMIT_FSIZE, &cap);
    rc = avi_close(&a);
    setrlimit(RLIMIT_FSIZE, &old);
    seen = check(path, 0, &frames);
    printf("full at index: close=%d, %ld of 40 complete video chunks\n", rc, seen);
    if (rc != -1 || seen != 40) return 1;
    puts("PASS interrupted and disk-full recordings retain valid chunk boundaries");
    return 0;
}
