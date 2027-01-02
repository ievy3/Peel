// pmenu.h - Peel pause menu, drawn at panel resolution in the style of the PeeledOS menu (Carts look).
// Self-contained (no DRM/GL) so the PC harness draws the very same pictures.
// FreeType is dlopen()ed when the menu opens and closed with it: nothing stays in memory while a game runs.
// Fonts are the system menu's own files (/usr/share/banana): Inter for Latin, Fusion Pixel 12px for Hangul.
#include <ft2build.h>
#include FT_FREETYPE_H
#include <dlfcn.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int pm_light;
#define PM_ACCENT (pm_light?0xA44108u:0xFFA334u)
#define PM_INK    (pm_light?0x252321u:0xF1EDE2u)
#define PM_DIM    (pm_light?0x515157u:0x9A9AA2u)
#define PM_PANEL  (pm_light?0xFFFFFFu:0x1F2126u)
#define PM_HERO   (pm_light?0xF7F4EEu:0x191A1Fu)

static struct {
    void *lib; FT_Library ft; FT_Face lat, latb, han, ko;
    FT_Error (*init)(FT_Library *); FT_Error (*done)(FT_Library);
    FT_Error (*face)(FT_Library, const char *, FT_Long, FT_Face *); FT_Error (*dface)(FT_Face);
    FT_Error (*size)(FT_Face, FT_UInt, FT_UInt); FT_UInt (*idx)(FT_Face, FT_ULong);
    FT_Error (*load)(FT_Face, FT_UInt, FT_Int32);
} pm_ft;

static uint32_t *pm_px; static int pm_pitch, pm_W, pm_H;      // target: pm_W x pm_H (both panels stacked)
static double pm_X = 1.6;                                      // panel pixels per menu unit (640x480 units a screen)
static int pm_oy;                                              // y offset of the screen being drawn (0 or panel height)

static void pm_fonts_close(void) {
    if (pm_ft.lat) pm_ft.dface(pm_ft.lat);
    if (pm_ft.latb) pm_ft.dface(pm_ft.latb);
    if (pm_ft.ko) pm_ft.dface(pm_ft.ko);
    if (pm_ft.han) pm_ft.dface(pm_ft.han);
    if (pm_ft.ft) pm_ft.done(pm_ft.ft);
    if (pm_ft.lib) dlclose(pm_ft.lib);
    memset(&pm_ft, 0, sizeof pm_ft);
}
// dir: folder holding banana/fonts and rnds/fonts. 0 = fonts ready; otherwise the caller uses its old bitmap menu.
static int pm_fonts_open(const char *dir) {
    memset(&pm_ft, 0, sizeof pm_ft);
    if (!(pm_ft.lib = dlopen("libfreetype.so.6", RTLD_NOW | RTLD_LOCAL))) return -1;
#define PMS(f, n) if (!(*(void **)&pm_ft.f = dlsym(pm_ft.lib, n))) { pm_fonts_close(); return -1; }
    PMS(init, "FT_Init_FreeType") PMS(done, "FT_Done_FreeType") PMS(face, "FT_New_Face") PMS(dface, "FT_Done_Face")
    PMS(size, "FT_Set_Pixel_Sizes") PMS(idx, "FT_Get_Char_Index") PMS(load, "FT_Load_Glyph")
#undef PMS
    char p[512];
    if (pm_ft.init(&pm_ft.ft)) { pm_ft.ft = NULL; pm_fonts_close(); return -1; }
    snprintf(p, sizeof p, "%s/banana/fonts/Inter-Medium.ttf", dir);
    if (pm_ft.face(pm_ft.ft, p, 0, &pm_ft.lat)) { pm_ft.lat = NULL; pm_fonts_close(); return -1; }
    snprintf(p, sizeof p, "%s/banana/fonts/Inter-SemiBold.ttf", dir);
    if (pm_ft.face(pm_ft.ft, p, 0, &pm_ft.latb)) pm_ft.latb = NULL;
    if (pm_ft.face(pm_ft.ft, "NotoSansKR-600.ttf", 0, &pm_ft.ko)) pm_ft.ko=NULL;
    snprintf(p, sizeof p, "%s/rnds/fonts/fusion-pixel-12px-proportional-zh_hans.ttf", dir);
    if (pm_ft.face(pm_ft.ft, p, 0, &pm_ft.han)) pm_ft.han = NULL;   // no Hangul font: Latin still works
    return 0;
}

static const char *pm_pick(int lang, const char *en, const char *ko, const char *cn, const char *tw) {
    return lang == 1 ? ko : lang == 2 ? cn : lang == 3 ? tw : en;
}

// ---------------------------------------------------------------- pixels
static inline void pm_blend(int x, int y, uint32_t c, int a) {   // a 0..255, y in screen coordinates
    y += pm_oy;
    if (a <= 0 || x < 0 || y < 0 || x >= pm_W || y >= pm_H) return;
    uint32_t *d = pm_px + (size_t)y * pm_pitch + x;
    if (a >= 255) { *d = c; return; }
    uint32_t o = *d; int ia = 255 - a;
    uint32_t r = (((c >> 16 & 255) * a + (o >> 16 & 255) * ia) + 127) / 255;
    uint32_t g = (((c >> 8 & 255) * a + (o >> 8 & 255) * ia) + 127) / 255;
    uint32_t b = (((c & 255) * a + (o & 255) * ia) + 127) / 255;
    *d = r << 16 | g << 8 | b;
}
static inline int pm_u(double u) { return (int)lround(u * pm_X); }
// coverage 0..255 of pixel (i, j) inside a w x h rounded rectangle of radius r (its own coordinates)
static int pm_cov(int i, int j, int w, int h, int r) {
    if (i < 0 || j < 0 || i >= w || j >= h) return 0;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    if ((i >= r && i < w - r) || (j >= r && j < h - r)) return 255;
    double dx = i + 0.5 - (i < r ? r : w - r), dy = j + 0.5 - (j < r ? r : h - r);
    double d = sqrt(dx * dx + dy * dy) - r + 0.5;
    return d >= 1 ? 0 : d <= 0 ? 255 : (int)((1 - d) * 255);
}
// a box like the OS menu's: flat body, hairline edge. Units.
static void pm_box(double x, double y, double w, double h, double r, uint32_t body, int body_a, uint32_t edge, int edge_a) {
    int X0 = pm_u(x), Y0 = pm_u(y), W = pm_u(x + w) - X0, H = pm_u(y + h) - Y0, R = pm_u(r);
    int hair = edge_a > 0 ? (pm_X >= 1.5 ? 2 : 1) : 0;
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
        int outer = pm_cov(i, j, W, H, R); if (!outer) continue;
        int inner = hair ? pm_cov(i - hair, j - hair, W - 2 * hair, H - 2 * hair, R > hair ? R - hair : 0) : outer;
        pm_blend(X0 + i, Y0 + j, body, inner * body_a / 255);
        if (outer > inner) pm_blend(X0 + i, Y0 + j, edge, (outer - inner) * edge_a / 255);
    }
}

// ---------------------------------------------------------------- text
static unsigned pm_utf8(const char **s) {
    const unsigned char *p = (const unsigned char *)*s; unsigned c = *p++;
    if (c >= 0xF0 && p[0] && p[1] && p[2]) { c = (c & 7) << 18 | (p[0] & 63) << 12 | (p[1] & 63) << 6 | (p[2] & 63); p += 3; }
    else if (c >= 0xE0 && p[0] && p[1]) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; }
    else if (c >= 0xC0 && p[0]) { c = (c & 31) << 6 | (p[0] & 63); p++; }
    *s = (const char *)p; return c;
}
// the face for a code point: Hangul (and anything Inter lacks) from the pixel font
static FT_Face pm_face_for(unsigned cp, int bold, FT_UInt *gi) {
    FT_Face l = bold && pm_ft.latb ? pm_ft.latb : pm_ft.lat;
    int hangul = (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x3130 && cp <= 0x318F) || (cp >= 0xAC00 && cp <= 0xD7AF);
    if ((hangul || (cp >= 0x3040 && cp <= 0x30FF)) && pm_ft.ko) { *gi=pm_ft.idx(pm_ft.ko,cp); if (*gi) return pm_ft.ko; }
    if (!hangul) { *gi = pm_ft.idx(l, cp); if (*gi) return l; }
    if (pm_ft.han) { *gi = pm_ft.idx(pm_ft.han, cp); if (*gi) return pm_ft.han; }
    *gi = pm_ft.idx(l, cp); return l;
}
// draws (or only measures when draw == 0) a line; px = pixel size; y = top of the line in units. Returns the width in pixels.
static int pm_text_px(int x, int ytop, int px, int bold, uint32_t c, int a, const char *s, int draw) {
    // Keep small-panel CJK labels at the requested size, and use the 12px grid on Plus.
    if (pm_ft.ko) pm_ft.size(pm_ft.ko,0,px);
    int hpx = pm_W==640 ? px : (px + 6) / 12 * 12; if (hpx < 12) hpx = 12;
    pm_ft.size(pm_ft.lat, 0, px); if (pm_ft.latb) pm_ft.size(pm_ft.latb, 0, px); if (pm_ft.han) pm_ft.size(pm_ft.han, 0, hpx);
    int base = ytop + (int)(pm_ft.lat->size->metrics.ascender >> 6);
    int pen = x;
    while (*s) {
        unsigned cp = pm_utf8(&s); FT_UInt gi;
        FT_Face f = pm_face_for(cp, bold, &gi);
        if (pm_ft.load(f, gi, draw ? FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT : FT_LOAD_DEFAULT)) continue;
        FT_GlyphSlot g = f->glyph;
        if (draw) {
            FT_Bitmap *b = &g->bitmap; int gx = pen + g->bitmap_left, gy = base - g->bitmap_top;
            if (f == pm_ft.han) gy += (int)lround(px * 0.06);           // the pixel font sits a little high next to Inter
            for (unsigned r = 0; r < b->rows; r++) for (unsigned q = 0; q < b->width; q++) {
                int v = b->pixel_mode == FT_PIXEL_MODE_MONO ? (b->buffer[r * b->pitch + q / 8] >> (7 - q % 8) & 1) * 255 : b->buffer[r * b->pitch + q];
                if (v) pm_blend(gx + q, gy + r, c, v * a / 255);
            }
        }
        pen += (int)((g->advance.x + 32) >> 6);
    }
    return pen - x;
}
static int pm_textw(double size, int bold, const char *s) { return pm_text_px(0, 0, pm_u(size), bold, 0, 0, s, 0); }
static void pm_text(double x, double y, double size, int bold, uint32_t c, const char *s) { pm_text_px(pm_u(x), pm_u(y), pm_u(size), bold, c, 255, s, 1); }
static void pm_rtext(double xr, double y, double size, int bold, uint32_t c, const char *s) { pm_text_px(pm_u(xr) - pm_textw(size, bold, s), pm_u(y), pm_u(size), bold, c, 255, s, 1); }
// Place the visible glyphs around the center of a menu row. Use the same
// pixel sizes, faces and CJK baseline adjustment as the drawing pass.
// `level` is what gets centered: the text itself, or a stand-in with the same baseline.
static void pm_level_text(double x,double center,int align,double size,int bold,uint32_t color,const char* text,const char* level) {
    int px=pm_u(size);
    int width=pm_text_px(0,0,px,bold,0,0,text,0);
    int top=px*2,bottom=-px*2;
    const char* s=level;
    while (*s) {
        FT_UInt gi;
        FT_Face face=pm_face_for(pm_utf8(&s),bold,&gi);
        if (pm_ft.load(face,gi,FT_LOAD_TARGET_LIGHT)) continue;
        const FT_Glyph_Metrics* g=&face->glyph->metrics;
        if (!g->height) continue;
        int start=(face==pm_ft.han?(int)lround(px*0.06):0)-(int)(g->horiBearingY>>6);
        int end=start+(int)((g->height+63)>>6);
        if(start<top)top=start;
        if(end>bottom)bottom=end;
    }
    if(top>=bottom)return;
    int base=pm_u(center)-(top+bottom)/2;
    int y=base-(int)(pm_ft.lat->size->metrics.ascender>>6);
    pm_text_px(pm_u(x)-width*align/2,y,px,bold,color,255,text,1);
}
static void pm_row_text(double x,double center,int align,double size,int bold,uint32_t color,const char* text) {
    pm_level_text(x,center,align,size,bold,color,text,text);
}
// Keys and typed text share one baseline: the middle of a capital is the middle of the box,
// so q and g hang below it instead of riding up. Other scripts keep their own shape.
static void pm_line_text(double x,double center,int align,double size,int bold,uint32_t color,const char* text) {
    int own=!*text;
    for(const char* s=text;*s;)if(pm_utf8(&s)>=0x500)own=1;
    pm_level_text(x,center,align,size,bold,color,text,own?text:"H");
}
// one line cut to fit width (units) with an ellipsis
static void pm_fit(char *s, double size, int bold, double width) {
    if (pm_textw(size, bold, s) <= pm_u(width)) return;
    size_t n = strlen(s);
    while (n > 0) {
        do n--; while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80);
        char t[256]; snprintf(t, sizeof t, "%.*s…", (int)n, s);
        if (pm_textw(size, bold, t) <= pm_u(width)) { strcpy(s, t); return; }
    }
}
#include "help-wrap.h"
static int pm_help_width(const char *s,void *context) {
    return pm_textw(*(double*)context,0,s);
}
static int pm_para(double x, double y, double width, double size, double lh, int maxl, uint32_t c, const char *s) {
    char lines[3][HELP_BYTES];
    int n=help_wrap(s,pm_u(width),lines,maxl>3?3:maxl,pm_help_width,&size);
    for(int i=0;i<n;i++)pm_text(x,y+i*lh,size,0,c,lines[i]);
    return n;
}
// The same in the middle of a box, whether the language needs one line or more.
static void pm_para_mid(double x,double top,double height,double width,double size,double lh,int maxl,uint32_t c,const char* s) {
    char lines[3][HELP_BYTES];
    int n=help_wrap(s,pm_u(width),lines,maxl>3?3:maxl,pm_help_width,&size);
    for(int i=0;i<n;i++)pm_row_text(x,top+height/2+(i-(n-1)/2.)*lh,0,size,0,c,lines[i]);
}
// a small left/right arrow (filled triangle), units
static void pm_arrow(double x, double ymid, double s, int right, uint32_t c) {
    int X0 = pm_u(x), Y = pm_u(ymid), S = pm_u(s);
    for (int j = -S; j <= S; j++) { int w = S - abs(j); for (int i = 0; i < w; i++) pm_blend(right ? X0 + i : X0 + S - 1 - i, Y + j, c, 255); }
}
// a button chip: [KEY] label. Returns its width in units.
static double pm_chip(double x, double y, const char *key, const char *label, int right_align) {
    double ks = 13, ls = 15, kw = pm_textw(ks, 1, key) / pm_X + 12, lw = pm_textw(ls, 0, label) / pm_X;
    double w = 8 + kw + 8 + lw + 12, h = 34;
    if (right_align) x -= w;
    pm_box(x, y, w, h, 9, PM_HERO, 255, 0xFFFFFF, 60);
    pm_box(x + 6, y + 6, kw, h - 12, 5, 0xE6E7EA, 255, 0, 0);
    pm_row_text(x + 6 + 6, y + h/2, 0, ks, 1, 0x17161C, key);
    pm_row_text(x + 8 + kw + 8, y + h/2, 0, ls, 0, PM_INK, label);
    return w;
}

// ---------------------------------------------------------------- background: the paused game, blurred and dark
// src: w x h RGBA rows bottom-up (glReadPixels). r: the screen's rectangle in frame coordinates (top-left origin).
// Writes one panel (pw x ph) at dst rows [oy, oy+ph).
static void pm_bg(uint32_t *dst, int pitch, int oy, int pw, int ph, const unsigned char *src, int w, int h, int rx, int ry, int rw, int rh) {
    enum { GW = 40, GH = 30 };
    static float grid[GH][GW][3];
    for (int gy = 0; gy < GH; gy++) for (int gx = 0; gx < GW; gx++) {
        int x0 = rx + rw * gx / GW, x1 = rx + rw * (gx + 1) / GW, y0 = ry + rh * gy / GH, y1 = ry + rh * (gy + 1) / GH;
        float s[3] = {0, 0, 0}; int n = 0;
        for (int y = y0; y < y1; y += 2) for (int x = x0; x < x1; x += 2) {
            if (!src || x < 0 || y < 0 || x >= w || y >= h) continue;
            const unsigned char *p = src + ((size_t)(h - 1 - y) * w + x) * 4;
            s[0] += p[0]; s[1] += p[1]; s[2] += p[2]; n++;
        }
        for (int c = 0; c < 3; c++) grid[gy][gx][c] = n ? s[c] / n : 0;
    }
    for (int y = 0; y < ph; y++) {
        float fy = (y + 0.5f) * GH / ph - 0.5f; int y0 = (int)floorf(fy); float ty = fy - y0;
        int ya = y0 < 0 ? 0 : y0, yb = y0 + 1 >= GH ? GH - 1 : y0 + 1;
        uint32_t *row = dst + (size_t)(oy + y) * pitch;
        for (int x = 0; x < pw; x++) {
            float fx = (x + 0.5f) * GW / pw - 0.5f; int x0 = (int)floorf(fx); float tx = fx - x0;
            int xa = x0 < 0 ? 0 : x0, xb = x0 + 1 >= GW ? GW - 1 : x0 + 1;
            uint32_t o = 0;
            for (int c = 0; c < 3; c++) {
                float v = (grid[ya][xa][c] * (1 - tx) + grid[ya][xb][c] * tx) * (1 - ty) + (grid[yb][xa][c] * (1 - tx) + grid[yb][xb][c] * tx) * ty;
                int q = pm_light ? (int)(v*0.10f+222) : (int)(v * 0.30f + 12);                   // dark, with a little of the menu's own tone
                o = o << 8 | (uint32_t)(q > 255 ? 255 : q);
            }
            row[x] = o;
        }
    }
}

// ---------------------------------------------------------------- the menu
enum { PM_ROWS_MAX = 11 };
enum row_relaunch { ROW_NOW, ROW_RELAUNCH, ROW_CHANGED };
struct pm_view {
    int options;
    int page, details, profile, trial;
    struct overlay_temps temperatures;
    unsigned scale_mode, scale_status;
    char played[32];
    const char* notice;
    int lang, sel, n;                                   // lang: 0 en, 1 ko, 2 zh-cn, 3 zh-hant
    const char *label[PM_ROWS_MAX]; char value[PM_ROWS_MAX][48]; int stepper[PM_ROWS_MAX];
    const char *help[PM_ROWS_MAX];
    char title[HELP_BYTES], sub[96], clock[16]; int battery;   // battery: % or -1
    const char *keys;                                   // the shortcut line
    int shortcuts;                                      // the upper panel lists every shortcut
    int changed;                                        // settings waiting for a relaunch
    unsigned char relaunch[PM_ROWS_MAX], blocked[PM_ROWS_MAX]; // enum row_relaunch, enum setting_block
    const uint32_t *thumb; int thumb_w, thumb_h;        // the paused top screen, small (or NULL)
};
// bottom screen layout (units), shared with the touch mapping
#define PM_ROW_Y0 66.0
// Preserve the larger Resume/test control and the spacing of the other tabs.
static int pm_row_y(int n,int i) { return PM_ROW_Y0 + (n==11 && i ? 46+(i-1)*31 : n==10 && i ? 46+(i-1)*35 : n==9 && i ? 50+(i-1)*39 : i*(n==7 ? 42 : n==8 ? 45 : 50)); }
static int pm_row_h(int n,int i) { return n==11 && i ? 28 : n==10 && i ? 31 : n==9 && i ? 35 : n==7 ? 38 : n==8 ? 40 : 44; }
#define PM_ROW_X  20.0
#define PM_ROW_W  600.0
#define PM_FOOT_Y 432.0
#define PM_STEP_LEFT 468.0        // the "<" of a value row; touches left of PM_STEP_SPLIT step down
#define PM_STEP_SPLIT 504.0

// the paused top screen as a small picture with round corners (units); a plain tile if there is none
static void pm_thumb(double x, double y, double w, double h, double r, const struct pm_view *v) {
    if (!v->thumb) { pm_box(x, y, w, h, r, 0x2A2D35, 255, 0, 0); pm_text(x + w / 2 - pm_textw(22, 1, "3DS") / pm_X / 2, y + h / 2 - 14, 22, 1, PM_DIM, "3DS"); return; }
    int X0 = pm_u(x), Y0 = pm_u(y), W = pm_u(x + w) - X0, H = pm_u(y + h) - Y0, R = pm_u(r);
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
        int c = pm_cov(i, j, W, H, R); if (!c) continue;
        int sx = i * v->thumb_w / W, sy = j * v->thumb_h / H;
        pm_blend(X0 + i, Y0 + j, v->thumb[(size_t)sy * v->thumb_w + sx], c);
    }
    pm_box(x, y, w, h, r, 0, 0, 0xFFFFFF, 40);
}
// makes the thumbnail: frame region (top-left origin) of a bottom-up RGBA frame, box-filtered to tw x th
static void pm_thumb_make(uint32_t *out, int tw, int th, const unsigned char *src, int w, int h, int rx, int ry, int rw, int rh) {
    for (int ty = 0; ty < th; ty++) for (int tx = 0; tx < tw; tx++) {
        int x0 = rx + rw * tx / tw, x1 = rx + rw * (tx + 1) / tw, y0 = ry + rh * ty / th, y1 = ry + rh * (ty + 1) / th;
        unsigned s0 = 0, s1 = 0, s2 = 0, n = 0;
        for (int yy = y0; yy < (y1 > y0 ? y1 : y0 + 1); yy++) for (int xx = x0; xx < (x1 > x0 ? x1 : x0 + 1); xx++) {
            if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
            const unsigned char *p = src + ((size_t)(h - 1 - yy) * w + xx) * 4; s0 += p[0]; s1 += p[1]; s2 += p[2]; n++;
        }
        out[(size_t)ty * tw + tx] = n ? (s0 / n) << 16 | (s1 / n) << 8 | (s2 / n) : 0;
    }
}
static void pm_temperature(char *out, size_t n, const char *sensor, int c) {
    if (c<0) snprintf(out,n,"%s  —",sensor);
    else snprintf(out,n,"%s  %d°C",sensor,c);
}
// Only filenames need extension stripping. Custom titles keep punctuation.
static void pm_title(char out[HELP_BYTES],const char* name,const char* filename) {
    int custom=name && *name;
    const char *start=custom?name:filename,*end=start;
    while(*end) {
        const char* next=end;
        help_next(&next);
        if(next-start>=HELP_BYTES)break;
        end=next;
    }
    memcpy(out,start,end-start);
    out[end-start]=0;
    if(!custom) {
        char *dot=strrchr(out,'.');
        if(dot && dot!=out)*dot=0;
        for(char *q=out;*q;q++)if(*q=='_')*q=' ';
    }
}
static void pm_draw_top(const struct pm_view *v) {
    pm_oy = 0;
    // status line
    pm_text(28, 18, 17, 1, PM_ACCENT, "Peel");
    pm_text(28 + pm_textw(17, 1, "Peel") / pm_X + 10, 18, 17, 0, PM_DIM, pm_pick(v->lang, "Paused", "일시정지", "已暂停", "已暫停"));
    char st[48];
    if (v->battery >= 0) snprintf(st, sizeof st, "%s   %d%%", v->clock, v->battery); else snprintf(st, sizeof st, "%s", v->clock);
    pm_rtext(612, 18, 17, 0, PM_INK, st);
    // the game card
    pm_box(24, 56, 592, 132, 16, PM_HERO, 235, 0xFFFFFF, 20);
    pm_thumb(44, 76, 152, 92, 10, v);
    if(pm_textw(23,1,v->title)<=pm_u(378))pm_text(216,81,23,1,PM_INK,v->title);
    else pm_para(216,66,378,18,25,2,PM_INK,v->title);
    pm_text(216, 124, 17, 0, PM_ACCENT, v->sub);
    char cpu[32], gpu[32];
    pm_temperature(cpu,sizeof cpu,"CPU",v->temperatures.cpu);
    pm_temperature(gpu,sizeof gpu,"GPU",v->temperatures.gpu);
    pm_text(216, 150, 16, 1, pm_light?0x00659A:0x7FD1FF, cpu);
    pm_text(366, 150, 16, 1, pm_light?0x006944:0x81EAB2, gpu);
    // the selected row, explained
    pm_box(24, 204, 592, 200, 16, PM_PANEL, 235, 0xFFFFFF, 20);
    pm_text(48, 222, 15, 1, PM_DIM, pm_pick(v->lang, "Selected", "선택한 항목", "当前项目", "目前項目"));
    char h[256]; snprintf(h, sizeof h, "%s", v->label[v->sel]);
    int available=544;
    if (v->stepper[v->sel] && v->value[v->sel][0]) {
        char val[96]; snprintf(val,sizeof val,"%s",v->value[v->sel]);
        pm_fit(val,18,0,212);
        available-=18+(int)ceil(pm_textw(18,0,val)/pm_X);
        pm_rtext(592,254,18,0,PM_ACCENT,val);
    }
    int size=pm_textw(23,1,h)>pm_u(available)?19:23;
    pm_fit(h,size,1,available);
    pm_text(48,250+(23-size)/2,size,1,PM_INK,h);
    pm_para(48, 298, 544, 18, 30, 3, pm_light?PM_DIM:0xC9C6BE, v->help[v->sel] ? v->help[v->sel] : "");
    // the shortcuts that work while playing
    if (v->keys) { char k[256]; snprintf(k, sizeof k, "%s", v->keys); pm_fit(k, 15, 0, 592); pm_text(320 - pm_textw(15, 0, k) / pm_X / 2, 428, 15, 0, PM_DIM, k); }
}
#include "panel.h"
// px: pw x (2*ph) target, top panel above the bottom one. bg: same size, the prepared background, or NULL when pm_bg drew it into px
static void pm_draw(uint32_t *px, int pitch, int pw, int ph, const uint32_t *bg, const struct pm_view *v) {
    pm_px = px; pm_pitch = pitch; pm_W = pw; pm_H = 2 * ph; pm_X = ph / 480.0;
    if (bg) for (int y = 0; y < 2 * ph; y++) memcpy(px + (size_t)y * pitch, bg + (size_t)y * pw, (size_t)pw * 4);   // NULL: px already holds the background
    if (v->shortcuts) pm_draw_shortcuts(v->lang);
    else if (v->details) pm_draw_top(v);
    pm_draw_bottom(v, ph);
}
// touch on the bottom panel in units (0..640, 0..480): row index, -1 none; *side = -1 left half, 1 right half
static int pm_hit(double ux, double uy, int n, int *side) {
    if (ux < PM_ROW_X || ux > PM_ROW_X + PM_ROW_W || uy < PM_ROW_Y0) return -1;
    for (int i=0;i<n;++i) {
        int y=pm_row_y(n,i);
        if (uy>=y && uy<y+pm_row_h(n,i)) {
            *side = ux < PM_STEP_SPLIT ? -1 : 1;
            return i;
        }
    }
    return -1;
}
// the footer chips: -2 = B (close), -3 = A
static int pm_hit_foot(double ux, double uy) {
    if (uy < PM_FOOT_Y || uy > PM_FOOT_Y + 34) return 0;
    if (ux < 138) return -2;
    if (ux > 480) return -3;
    return 0;
}
