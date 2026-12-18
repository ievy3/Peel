// PC test of the recorder without the JPEG unit: colour conversion, timing, gaps, pause,
// audio and file splitting. The fake encoder returns one of three ready JPEGs (red, green,
// blue), chosen from the converted YUYV picture, so a wrong conversion shows up as a wrong
// colour in the file.
// Build: cc -O2 -std=gnu11 -DREC_FAKE_ENCODER -DREC_AVI_LIMIT=1500000 test-rec.c -lm -lpthread
#define _GNU_SOURCE
#include <math.h>
#include "rec-core.h"

static uint8_t *jpg[3]; static size_t jpg_n[3];
static int last_pick = -1, bad_colour;

static int fake(const uint8_t *yuyv, int w, int h, const uint8_t **out, size_t *len) {
    double y = 0, u = 0, v = 0; long n = 0;
    for (int r = 0; r < h; r += 7) for (int x = 0; x + 1 < w; x += 2) {
        const uint8_t *p = yuyv + ((size_t)r * w + x) * 2;
        y += p[0]; u += p[1]; v += p[3]; n++;
    }
    y /= n; u /= n; v /= n;
    // Expected full-range BT.601: red (76,85,255) green (150,44,21) blue (29,255,107)
    static const double ref[3][3] = {{76, 85, 255}, {150, 44, 21}, {29, 255, 107}};
    int pick = 0; double best = 1e9;
    for (int i = 0; i < 3; i++) {
        double d = fabs(y - ref[i][0]) + fabs(u - ref[i][1]) + fabs(v - ref[i][2]);
        if (d < best) { best = d; pick = i; }
    }
    if (best > 6) { bad_colour++; fprintf(stderr, "colour off: %.1f %.1f %.1f\n", y, u, v); }
    last_pick = pick;
    *out = jpg[pick]; *len = jpg_n[pick];
    return 0;
}

static void load(int i, const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(1); }
    fseek(f, 0, SEEK_END); jpg_n[i] = ftell(f); fseek(f, 0, SEEK_SET);
    jpg[i] = malloc(jpg_n[i]); if (fread(jpg[i], 1, jpg_n[i], f) != jpg_n[i]) exit(1); fclose(f);
}

static int conv_test(void) {
    // Random pictures against the float formulas: no channel may be off by more than 2.
    enum { W = 64, H = 32 };
    static uint8_t src[W * H * 4], yuyv[W * H * 2], yp[W * H], uv[W * H / 2], row[W * 8];
    srand(7);
    for (int i = 0; i < W * H * 4; i++) src[i] = rand() & 255;
    rec_to_yuyv(src, W * 4, W, H, yuyv, W * 2, row);
    rec_to_nv12(src, W * 4, W, H, yp, W, uv, W, row);
    int worst = 0;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        const uint8_t *p = src + (y * W + x) * 4;
        double fy = 0.299 * p[2] + 0.587 * p[1] + 0.114 * p[0];
        int d1 = abs((int)lround(fy) - yuyv[(y * W + x) * 2]);
        int d2 = abs((int)lround(fy) - yp[y * W + x]);
        if (d1 > worst) worst = d1;
        if (d2 > worst) worst = d2;
        if (!(x & 1)) {
            const uint8_t *q = p + 4;
            double r = (p[2] + q[2]) / 2.0, g = (p[1] + q[1]) / 2.0, b = (p[0] + q[0]) / 2.0;
            double cb = 128 - 0.168736 * r - 0.331264 * g + 0.5 * b, cr = 128 + 0.5 * r - 0.418688 * g - 0.081312 * b;
            int d3 = abs((int)lround(cb) - yuyv[(y * W + x) * 2 + 1]), d4 = abs((int)lround(cr) - yuyv[(y * W + x) * 2 + 3]);
            if (d3 > worst) worst = d3;
            if (d4 > worst) worst = d4;
        }
    }
    printf("conversion: worst difference %d\n", worst);
    return worst <= 2 ? 0 : 1;
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: test-rec red.jpg green.jpg blue.jpg outprefix\n"); return 2; }
    if (conv_test()) return 1;
    load(0, argv[1]); load(1, argv[2]); load(2, argv[3]);
    rec_fake_encode = fake;
    enum { W = 400, H = 480 };
    static uint8_t pix[REC_SLOTS][W * H * 4];
    for (int i = 0; i < REC_SLOTS; i++) { rec.slot[i].dma_fd = -1; rec.slot[i].map = pix[i]; rec.slot[i].stride = W * 4; }
    if (rec_start(argv[4], W, H, 85)) { fprintf(stderr, "start: %s\n", rec.err); return 1; }
    // 5 seconds of a 60 Hz game: 0-1 s red, 1-2 s green, 2-3 s nothing arrives (stall),
    // 3-4 s menu open (paused, must not appear in the file), 4-5 s blue.
    double t0 = rec_now(); long phase = 0;
    int16_t tone[800 * 2];
    for (int f = 0; f < 300; f++) {
        double due = t0 + f / 60.0; double now = rec_now(); if (due > now) usleep((useconds_t)((due - now) * 1e6));
        int sec = f / 60;
        if (sec == 3 && !rec.paused) rec_pause(1);
        if (sec == 4 && rec.paused) rec_pause(0);
        if (sec != 3) {
            for (int k = 0; k < 800; k++) { int16_t v = (int16_t)(8000 * sin(phase++ * 2 * M_PI * 440 / 48000)); tone[2 * k] = tone[2 * k + 1] = v; }
            rec_audio(tone, 800);
        }
        if (sec == 2 || sec == 3 || (f & 1)) continue;
        int s = rec_slot_acquire(); if (s < 0) continue;
        uint32_t c = sec == 0 ? 0x00FF0000 : sec == 1 ? 0x0000FF00 : 0x000000FF;   // XRGB
        uint32_t *p = (uint32_t *)pix[s]; for (int i = 0; i < W * H; i++) p[i] = c;
        rec_slot_submit(s, rec_now());
    }
    int e = rec_stop();
    printf("stop=%d parts=%d frames=%llu encoded=%u repeated=%u skipped=%u audio_dropped=%u bad_colour=%d err='%s'\n",
           e, rec.part, (unsigned long long)rec.written, rec.encoded, rec.repeated, rec.skipped, rec.audio_dropped, bad_colour, rec.err);
    return e || bad_colour;
}
