// SPDX-License-Identifier: GPL-3.0-or-later
// Library and pause menu share the same 24-unit outlines and row mapping.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

// Shared 640 x 480 design units for the library and pause menu.
enum { PEEL_EDGE=22, PEEL_INNER=596, PEEL_GAP=12,
       PEEL_HEADING=23, PEEL_ROW=18, PEEL_BODY=17, PEEL_HINT=15, PEEL_ACTION=19 };
enum PeelMark {
    MARK_RESOLUTION,
    MARK_FIT,
    MARK_UPSCALE,
    MARK_SKIP,
    MARK_FPS,
    MARK_SHARP,
    MARK_TEXTURE,
    MARK_PACE,
    MARK_COMPILE,
    MARK_MULTIPLY,
    MARK_CACHE,
    MARK_UI_LANG,
    MARK_THEME,
    MARK_LANGUAGE,
    MARK_REGION,
    MARK_CONSOLE,
    MARK_CPU,
    MARK_RECLAIM,
    MARK_STICK,
    MARK_DEADZONE,
    MARK_MIC,
    MARK_FAST,
    MARK_TILT,
    MARK_DEDUP,
    MARK_DEPTH,
    MARK_BOTTOM,
    MARK_REUSE,
    MARK_LOG,
    MARK_HALF,
    MARK_MODS,
    MARK_CALIBRATE,
    MARK_MAPPING, MARK_RENAME,
    MARK_PLAY,
    MARK_VOLUME,
    MARK_SUN,
    MARK_SAVE,
    MARK_LOAD,
    MARK_QUIT,
    MARK_BACK,
    MARK_AUTO,
    MARK_SCREENS,
    MARK_CUBE,
    MARK_CHIP,
    MARK_CHECK,
    MARK_CLOCK,
    MARK_TIME,
    MARK_COMPARE,
    MARK_SPARK,
    MARK_ADVICE,
    MARK_PAUSE,
    MARK_SLIDERS,
    MARK_FOLDER,
    MARK_INSTALL,
    MARK_INFO,
    MARK_CHEATS,
    MARK_GRAPH,
    MARK_AUDIO,
    MARK_UPDATE,
    MARK_NOTES,
    MARK_LAYOUT,
    MARK_RESUME,
    MARK_UNDO,
    MARK_SHIELD,
    MARK_EXPORT,
    MARK_NO_MODS,
    MARK_ERASE,
    MARK_APPLY,
    MARK_ERASE_ALL,
    MARK_LIBRARY,
    MARK_CACHE_ALL,
    MARK_STYLUS,
    MARK_BACKUP,
    MARK_RECONNECT,
    MARK_SPEED,
    MARK_FIND,
    MARK_POWER,
    MARK_PREVIEW,
    MARK_DOWNLOAD,
    MARK_LOCK,
    MARK_LOWER_AUTO,
    MARK_DUAL_AUTO,
    MARK_ANIMATIONS, MARK_FONT, MARK_GEOMETRY,
    MARK_FF_AUDIO,
    MARK_TOP_LIGHT, MARK_BOTTOM_LIGHT, MARK_ALIGN_TOP, MARK_WALLPAPER,
    MARK_MEMBER, MARK_HOST, MARK_JOIN, MARK_RECORD, MARK_VIDEO, MARK_CAMERA, MARK_TAG,
    MARK_COIN,
    MARK_SWAP_SCREENS,
    MARK_API,
    MARK_LCD, MARK_STRENGTH, MARK_TARGET, MARK_COLOR, MARK_VERT, MARK_LOOKAHEAD, MARK_SCALING, MARK_LATENCY, MARK_DRIVER, MARK_SLIDER, MARK_TIMING,
    MARK_RESTART,
    MARK_TROPHY,
    MARK_COUNT
};

// Same order as peel::options. Each row has a dedicated symbol.
static const unsigned char peel_setting_marks[]={
    MARK_RESOLUTION, MARK_FIT, MARK_UPSCALE, MARK_SKIP, MARK_FPS,
    MARK_SHARP, MARK_TEXTURE, MARK_PACE, MARK_COMPILE, MARK_MULTIPLY, MARK_CACHE,
    MARK_UI_LANG, MARK_THEME, MARK_LANGUAGE, MARK_REGION, MARK_CONSOLE, MARK_CPU, MARK_RECLAIM,
    MARK_STICK, MARK_DEADZONE, MARK_MIC, MARK_FAST, MARK_FF_AUDIO, MARK_TILT,
    MARK_DEDUP, MARK_DEPTH, MARK_BOTTOM, MARK_REUSE, MARK_LOG, MARK_HALF, MARK_GEOMETRY, MARK_MODS,
    MARK_API,
    MARK_LCD, MARK_STRENGTH, MARK_TARGET, MARK_COLOR, MARK_VERT, MARK_LOOKAHEAD, MARK_SCALING, MARK_LATENCY, MARK_DRIVER, MARK_SLIDER, MARK_TIMING,
#ifdef PEEL_IDLE_HEADER
    MARK_BOTTOM_LIGHT,
#endif
};

// An 8 KiB coverage tile keeps the stroke even where segments join.
// Only pixels close to a stroke are evaluated. No bitmap cache or heap use.
struct PeelInk {
    float scale,pen;
    int width,height,ox,oy;
    unsigned char alpha[256*32];
};
static inline void peel_stroke(struct PeelInk* m,float x,float y,float u,float v,float radius) {
    // A negative radius means a round-ended line. Otherwise draw a rounded box
    // outline, including circles when both dimensions equal the diameter.
    float s=m->scale;
    x=x*s-m->ox; y=y*s-m->oy;
    u=u*s-m->ox; v=v*s-m->oy;
    float band=m->pen+.5f;
    int left=(int)fmaxf(0,fminf(x,u)-band),right=(int)fminf(m->width,fmaxf(x,u)+band+1);
    int top=(int)fmaxf(0,fminf(y,v)-band),bottom=(int)fminf(m->height,fmaxf(y,v)+band+1);
    if(right<=left || bottom<=top)return;
    float dx=u-x,dy=v-y,rr=radius*s;
    float inv=1.f/fmaxf(.0001f,dx*dx+dy*dy);
    for(int j=top;j<bottom;++j)for(int i=left;i<right;++i) {
        float a=i+.5f-x,b=j+.5f-y,d;
        if(radius<0) {
            float t=fminf(1.f,fmaxf(0.f,(a*dx+b*dy)*inv));
            a-=t*dx; b-=t*dy;
            d=sqrtf(a*a+b*b);
        } else {
            a=fabsf(a-dx*.5f)-dx*.5f+rr;
            b=fabsf(b-dy*.5f)-dy*.5f+rr;
            float inside=fminf(0,fmaxf(a,b));
            a=fmaxf(a,0);b=fmaxf(b,0);
            d=fabsf(sqrtf(a*a+b*b)+inside-rr);
        }
        if(d>=band)continue;
        unsigned char* q=m->alpha+j*m->width+i;
        unsigned char coverage=(unsigned char)(255*fminf(1,band-d)+.5f);
        if(coverage>*q)*q=coverage;
    }
}
static inline void peel_outline(struct PeelInk* m,int kind) {
#define PEEL_PATH(...) do { static const int8_t pts[]={__VA_ARGS__}; \
    for(unsigned n=2;n+1<sizeof pts;n+=2) \
        peel_stroke(m,pts[n-2],pts[n-1],pts[n],pts[n+1],-1); } while(0)
#define PEEL_BOX(x,y,u,v,r) peel_stroke(m,x,y,u,v,r)
#define PEEL_RING(x,y,r) peel_stroke(m,(x)-(r),(y)-(r),(x)+(r),(y)+(r),r)
#define PEEL_DOT(x,y) peel_stroke(m,x,y,x,y,-1)
    switch(kind) {
    case MARK_RESOLUTION:
        PEEL_PATH(2,9,2,3,8,3);
        PEEL_PATH(16,3,22,3,22,9);
        PEEL_PATH(22,15,22,21,16,21);
        PEEL_PATH(8,21,2,21,2,15);
        PEEL_PATH(8,16,16,8);
        PEEL_PATH(11,8,16,8,16,13);
        break;
    case MARK_SCALING:
        PEEL_BOX(3,3,21,21,2);
        PEEL_PATH(3,13,9,13,9,8,15,8,15,3);
        PEEL_PATH(10,21,10,16,16,16,16,11,21,11);
        break;
    case MARK_LATENCY:
        PEEL_PATH(2,12,6,12,10,3,14,21,18,12,22,12);
        break;
    case MARK_DRIVER:
        PEEL_BOX(6,3,18,13,2);
        PEEL_PATH(3,18,21,18);
        PEEL_PATH(17,15,21,18,17,21);
        break;
    case MARK_SLIDER:
        PEEL_PATH(12,2,12,22);
        PEEL_BOX(7,15,17,20,1);
        PEEL_PATH(17,4,20,4);
        break;
    case MARK_TIMING:
        PEEL_BOX(3,3,21,21,9);
        PEEL_PATH(12,7,12,12,16,14);
        break;
    case MARK_LOOKAHEAD:
        PEEL_BOX(2,5,12,19,2);
        PEEL_PATH(6,9,9,12,6,15);
        PEEL_PATH(16,5,22,12,16,19);
        break;
    case MARK_VERT:
        PEEL_BOX(2,2,22,22,3);
        PEEL_PATH(8,9,12,5,16,9);
        PEEL_PATH(8,15,12,19,16,15);
        PEEL_PATH(12,5,12,19);
        break;
    case MARK_FIT:
        PEEL_BOX(2,4,22,20,3);
        PEEL_PATH(9,9,6,12,9,15);
        PEEL_PATH(15,9,18,12,15,15);
        PEEL_PATH(6,12,18,12);
        break;
    case MARK_UPSCALE:
        PEEL_BOX(3,12,12,21,2);
        PEEL_PATH(3,8,3,4,7,4);
        PEEL_PATH(16,21,21,21,21,17);
        PEEL_PATH(12,10,20,2);
        PEEL_PATH(14,2,20,2,20,8);
        break;
    case MARK_SKIP:
        PEEL_PATH(4,5,15,12,4,19,4,5);
        PEEL_PATH(19,5,19,19);
        break;
    case MARK_FPS:
        PEEL_PATH(3,17,2,14,2,11,4,7,8,4,12,3,16,4,20,7,22,11,22,14,21,17);
        PEEL_PATH(6,19,18,19);
        PEEL_PATH(12,14,17,9);
        PEEL_RING(12,14,1);
        PEEL_PATH(6,11,7,11);
        PEEL_PATH(11,7,11,8);
        break;
    case MARK_SHARP:
        PEEL_PATH(2,18,10,5,14,12,17,8,22,18,2,18);
        PEEL_PATH(10,5,10,18);
        PEEL_PATH(10,13,13,18);
        PEEL_PATH(18,2,18,4);
        PEEL_PATH(20,4,22,4);
        break;
    case MARK_LCD:
        PEEL_BOX(2,4,22,20,2);
        PEEL_PATH(7,5,7,19); PEEL_PATH(12,5,12,19); PEEL_PATH(17,5,17,19);
        PEEL_PATH(3,12,21,12);
        break;
    case MARK_STRENGTH:
        PEEL_PATH(3,20,3,17); PEEL_PATH(9,20,9,13);
        PEEL_PATH(15,20,15,9); PEEL_PATH(21,20,21,4);
        break;
    case MARK_TARGET:
        PEEL_BOX(4,2,20,10,2);
        PEEL_BOX(4,14,20,22,2);
        PEEL_PATH(9,6,15,6);
        PEEL_PATH(9,18,15,18);
        break;
    case MARK_COLOR:
        PEEL_RING(12,8,6);
        PEEL_RING(8,15,6);
        PEEL_RING(16,15,6);
        break;
    case MARK_TEXTURE:
        PEEL_BOX(3,3,21,21,2);
        PEEL_PATH(3,12,21,12);
        PEEL_PATH(12,3,12,21);
        PEEL_PATH(6,6,9,6,9,9,6,9,6,6);
        PEEL_PATH(15,15,18,15,18,18,15,18,15,15);
        break;
    case MARK_PACE:
        PEEL_PATH(3,21,8,3,14,3,16,9);
        PEEL_PATH(18,14,20,21,3,21);
        PEEL_PATH(5,16,18,16);
        PEEL_PATH(11,16,21,5);
        PEEL_PATH(16,7,19,10);
        break;
    case MARK_COMPILE:
        PEEL_PATH(7,3,3,3,3,21,7,21);
        PEEL_PATH(17,3,21,3,21,21,17,21);
        PEEL_PATH(14,6,9,13,15,13,11,18);
        break;
    case MARK_MULTIPLY:
        PEEL_PATH(2,8,10,16);
        PEEL_PATH(10,8,2,16);
        PEEL_PATH(14,10,22,10);
        PEEL_PATH(14,15,22,15);
        break;
    case MARK_CACHE:
        PEEL_BOX(3,3,21,21,4);
        PEEL_PATH(3,9,21,9);
        PEEL_PATH(3,15,21,15);
        PEEL_DOT(17,6);
        PEEL_DOT(17,12);
        PEEL_DOT(17,18);
        break;
    case MARK_FONT:
        PEEL_PATH(2,8,2,4,18,4,18,8);
        PEEL_PATH(10,4,10,20);
        PEEL_PATH(5,20,15,20);
        PEEL_PATH(15,13,22,13,22,16);
        PEEL_PATH(19,13,19,21);
        break;
    case MARK_UI_LANG:
        PEEL_PATH(3,21,3,6,5,3,19,3,21,5,21,15,19,17,8,17,3,21);
        PEEL_PATH(8,14,12,6,16,14);
        PEEL_PATH(10,11,14,11);
        break;
    case MARK_THEME:
        PEEL_RING(12,12,9.5);
        PEEL_PATH(12,3,12,21);
        PEEL_PATH(15,6,15,18);
        PEEL_PATH(18,8,18,16);
        break;
    case MARK_LANGUAGE:
        PEEL_PATH(2,6,14,6);
        PEEL_PATH(8,3,8,6);
        PEEL_PATH(11,6,10,10,7,14,3,17);
        PEEL_PATH(5,10,8,14,11,16);
        PEEL_PATH(12,21,17,10,22,21);
        PEEL_PATH(14,18,20,18);
        break;
    case MARK_REGION:
        PEEL_RING(12,12,9.5);
        PEEL_PATH(3,12,21,12);
        PEEL_PATH(12,3,9,7,8,12,9,17,12,21,15,17,16,12,15,7,12,3);
        break;
    case MARK_CONSOLE:
        PEEL_BOX(3,2,21,22,3);
        PEEL_PATH(3,12,21,12);
        PEEL_PATH(7,5,17,5,17,9,7,9,7,5);
        PEEL_PATH(6,17,10,17);
        PEEL_PATH(8,15,8,19);
        PEEL_DOT(16,18);
        PEEL_DOT(18,16);
        break;
    case MARK_CPU:
        PEEL_BOX(5,5,19,19,2);
        PEEL_PATH(9,2,9,5);
        PEEL_PATH(15,2,15,5);
        PEEL_PATH(9,19,9,22);
        PEEL_PATH(15,19,15,22);
        PEEL_PATH(2,9,5,9);
        PEEL_PATH(2,15,5,15);
        PEEL_PATH(19,9,22,9);
        PEEL_PATH(19,15,22,15);
        PEEL_PATH(5,13,9,13,11,9,13,15,15,11,19,11);
        break;
    case MARK_RECLAIM:
        PEEL_PATH(2,14,2,6,4,4,19,4,21,6,21,9);
        PEEL_PATH(2,14,11,14);
        PEEL_PATH(5,14,5,18);
        PEEL_PATH(9,14,9,18);
        PEEL_PATH(6,8,6,10);
        PEEL_PATH(10,8,10,10);
        PEEL_PATH(14,8,14,9);
        PEEL_PATH(14,15,15,12,18,11,21,13,22,16,21,19,18,21,15,20);
        PEEL_PATH(13,11,14,15,18,15);
        break;
    case MARK_STICK:
        PEEL_RING(15,6,4);
        PEEL_PATH(14,10,11,17);
        PEEL_PATH(8,13,5,13,3,19,4,21,20,21,21,19,19,13,17,13);
        break;
    case MARK_DEADZONE:
        PEEL_RING(12,12,9.5);
        PEEL_RING(12,12,4.7);
        PEEL_DOT(12,12);
        break;
    case MARK_MIC:
        PEEL_BOX(9,2,15,14,3);
        PEEL_PATH(5,10,5,12,6,15,9,17,12,18,15,17,18,15,19,12,19,10);
        PEEL_PATH(12,18,12,22);
        PEEL_PATH(8,22,16,22);
        break;
    case MARK_FF_AUDIO:
        PEEL_PATH(2,9,2,15);
        PEEL_PATH(6,5,6,19);
        PEEL_PATH(10,2,10,22);
        PEEL_PATH(14,7,18,12,14,17);
        PEEL_PATH(18,7,22,12,18,17);
        break;
    case MARK_FAST:
        PEEL_PATH(2,5,11,12,2,19,2,5);
        PEEL_PATH(13,5,22,12,13,19,13,5);
        break;
    case MARK_TILT:
        PEEL_PATH(3,11,16,6,20,15,7,20,3,11);
        PEEL_PATH(3,7,6,4,10,2);
        PEEL_PATH(3,3,3,7,7,7);
        PEEL_PATH(14,22,19,20,22,17);
        PEEL_PATH(22,21,22,17,18,17);
        PEEL_PATH(10,15,13,14);
        break;
    case MARK_DEDUP:
        PEEL_PATH(3,15,3,5,5,3,15,3);
        PEEL_BOX(7,7,21,21,3);
        PEEL_PATH(10,14,13,17,18,11);
        break;
    case MARK_DEPTH:
        PEEL_PATH(2,6,12,2,22,6,12,10,2,6);
        PEEL_PATH(2,11,12,15,22,11);
        PEEL_PATH(2,16,12,21,22,16);
        break;
    case MARK_BOTTOM:
        PEEL_BOX(3,2,21,9,2);
        PEEL_BOX(3,13,21,22,2);
        PEEL_PATH(7,17,17,17);
        PEEL_PATH(7,18,17,18);
        break;
    case MARK_REUSE:
        PEEL_BOX(3,2,21,9,2);
        PEEL_PATH(3,18,4,15,7,13,18,13,21,16);
        PEEL_PATH(21,12,21,16,17,16);
        PEEL_PATH(21,19,18,22,7,22,3,19);
        PEEL_PATH(3,22,3,18,7,18);
        break;
    case MARK_LOG:
        PEEL_PATH(2,4,2,20,22,20);
        PEEL_PATH(6,16,6,11);
        PEEL_PATH(11,16,11,5);
        PEEL_PATH(16,16,16,9);
        PEEL_PATH(21,16,21,3);
        break;
    case MARK_HALF:
        PEEL_PATH(2,9,9,9,9,2);
        PEEL_PATH(2,2,9,9);
        PEEL_PATH(22,15,15,15,15,22);
        PEEL_PATH(22,22,15,15);
        PEEL_PATH(15,3,21,3,21,9);
        PEEL_PATH(3,15,3,21,9,21);
        break;
    case MARK_GEOMETRY:
        PEEL_PATH(12,2,22,20,2,20,12,2);
        PEEL_PATH(7,11,17,11,12,20,7,11);
        break;
    case MARK_MODS:
        PEEL_PATH(3,8,3,6,9,6,9,4,10,2,13,2,15,4,15,6,20,6,20,11,22,12,22,15,20,16,18,15,18,21,3,21,3,16,6,16,8,14,8,12,6,10,3,10,3,8);
        break;
    case MARK_RENAME:
        PEEL_PATH(4,17,16,5,20,9,8,21,3,22,4,17);
        PEEL_PATH(13,8,17,12);
        PEEL_PATH(13,21,21,21);
        break;
    case MARK_MAPPING:
        PEEL_RING(12,5,2.5);
        PEEL_RING(5,12,2.5);
        PEEL_RING(19,12,2.5);
        PEEL_RING(12,19,2.5);
        break;
    case MARK_CALIBRATE:
        PEEL_RING(12,12,7.5);
        PEEL_PATH(2,12,6,12);
        PEEL_PATH(18,12,22,12);
        PEEL_PATH(12,2,12,6);
        PEEL_PATH(12,18,12,22);
        PEEL_RING(12,12,2);
        break;
    case MARK_PLAY:
        PEEL_PATH(6,4,8,3,21,12,8,21,6,20,6,4);
        break;
    case MARK_VOLUME:
        PEEL_PATH(3,9,7,9,12,4,12,20,7,15,3,15,3,9);
        PEEL_PATH(15,9,17,12,15,15);
        PEEL_PATH(18,5,21,9,21,15,18,19);
        break;
    case MARK_SUN:
        PEEL_RING(12,12,5);
        PEEL_PATH(12,2,12,4);
        PEEL_PATH(12,20,12,22);
        PEEL_PATH(2,12,4,12);
        PEEL_PATH(20,12,22,12);
        PEEL_PATH(5,5,6,6);
        PEEL_PATH(18,18,19,19);
        PEEL_PATH(5,19,6,18);
        PEEL_PATH(18,6,19,5);
        break;
    case MARK_SAVE:
        PEEL_PATH(4,3,16,3,21,8,21,20,20,21,4,21,3,20,3,4,4,3);
        PEEL_PATH(8,3,8,9,15,9,15,3);
        PEEL_PATH(8,21,8,14,16,14,16,21);
        break;
    case MARK_LOAD:
        PEEL_PATH(3,16,3,19,5,21,19,21,21,19,21,16);
        PEEL_PATH(12,3,12,15);
        PEEL_PATH(6,9,12,15,18,9);
        break;
    case MARK_QUIT:
        PEEL_PATH(10,3,5,3,3,5,3,19,5,21,10,21);
        PEEL_PATH(9,12,22,12);
        PEEL_PATH(16,6,22,12,16,18);
        break;
    case MARK_BACK:
        PEEL_PATH(10,4,2,12,10,20);
        PEEL_PATH(3,12,22,12);
        break;
    case MARK_AUTO:
        PEEL_PATH(2,8,2,3,22,3,22,8);
        PEEL_PATH(7,21,17,21);
        PEEL_PATH(2,16,2,21,4,21);
        PEEL_PATH(20,21,22,21,22,16);
        PEEL_PATH(7,9,3,12,7,15);
        PEEL_PATH(17,9,21,12,17,15);
        PEEL_PATH(3,12,21,12);
        break;
    case MARK_SCREENS:
        PEEL_BOX(2,2,22,10,2);
        PEEL_BOX(5,14,19,22,2);
        break;
    case MARK_CUBE:
        PEEL_PATH(12,2,21,7,21,17,12,22,3,17,3,7,12,2);
        PEEL_PATH(3,7,12,12,21,7);
        PEEL_PATH(12,12,12,22);
        break;
    case MARK_API:
        PEEL_PATH(12,3,22,8,12,13,2,8,12,3);
        PEEL_PATH(2,12,12,17,22,12);
        PEEL_PATH(2,16,12,21,22,16);
        break;
    case MARK_CHIP:
        PEEL_BOX(5,5,19,19,2);
        PEEL_BOX(9,9,15,15,1);
        PEEL_PATH(9,2,9,5);
        PEEL_PATH(15,2,15,5);
        PEEL_PATH(9,19,9,22);
        PEEL_PATH(15,19,15,22);
        PEEL_PATH(2,9,5,9);
        PEEL_PATH(2,15,5,15);
        PEEL_PATH(19,9,22,9);
        PEEL_PATH(19,15,22,15);
        break;
    case MARK_CHECK:
        PEEL_PATH(3,12,9,18,21,5);
        break;
    case MARK_COIN:
        PEEL_RING(12,12,9.5);
        PEEL_RING(12,12,5.5);
        PEEL_PATH(12,10,12,14);
        break;
    case MARK_CLOCK:
        PEEL_PATH(2,4,2,9,7,9);
        PEEL_PATH(2,9,5,5,9,3,15,3,19,6,21,10,21,14,19,18,15,21,9,21,5,19,3,16);
        PEEL_PATH(12,7,12,12,16,14);
        break;
    case MARK_TIME:
        PEEL_RING(12,13.5,8.5);
        PEEL_PATH(9,2,15,2);
        PEEL_PATH(12,2,12,5);
        PEEL_PATH(12,9,12,14,15,15);
        PEEL_PATH(19,6,21,4);
        break;
    case MARK_COMPARE:
        PEEL_PATH(3,7,21,7,16,2);
        PEEL_PATH(21,7,16,12);
        PEEL_PATH(21,17,3,17,8,22);
        PEEL_PATH(3,17,8,12);
        break;
    case MARK_SPARK:
        PEEL_PATH(10,3,12,9,14,11,20,13,14,15,12,17,10,22,8,17,6,15,2,13,6,11,8,9,10,3);
        PEEL_PATH(17,5,22,5);
        PEEL_PATH(20,2,20,8);
        break;
    case MARK_ADVICE:
        PEEL_PATH(9,18,8,15,5,12,5,7,8,3,12,2,16,3,19,7,19,12,16,15,15,18,9,18);
        PEEL_PATH(10,22,14,22);
        PEEL_PATH(12,18,12,12);
        PEEL_PATH(9,9,12,12,15,9);
        break;
    case MARK_PAUSE:
        PEEL_BOX(6,4,9,20,1);
        PEEL_BOX(15,4,18,20,1);
        break;
    case MARK_SLIDERS:
        PEEL_PATH(2,6,5,6);
        PEEL_RING(8,6,2.6);
        PEEL_PATH(11,6,22,6);
        PEEL_PATH(2,17,13,17);
        PEEL_RING(16,17,2.6);
        PEEL_PATH(19,17,22,17);
        break;
    case MARK_FOLDER:
        PEEL_PATH(2,5,10,5,13,8,21,8,22,9,22,18,20,20,4,20,2,18,2,5);
        PEEL_PATH(2,12,22,12);
        break;
    case MARK_INSTALL:
        PEEL_PATH(3,8,12,12,21,8);
        PEEL_PATH(3,8,3,17,12,22,21,17,21,8);
        PEEL_PATH(12,12,12,22);
        PEEL_PATH(12,2,12,8);
        PEEL_PATH(8,5,12,9,16,5);
        break;
    case MARK_INFO:
        PEEL_RING(12,12,9.5);
        PEEL_PATH(10,11,12,11,12,17);
        PEEL_PATH(9,17,15,17);
        PEEL_RING(12,7,0.5);
        break;
    case MARK_CHEATS:
        PEEL_PATH(2,19,16,5,19,8,5,22,2,19);
        PEEL_PATH(12,9,15,12);
        PEEL_PATH(4,3,4,9);
        PEEL_PATH(1,6,7,6);
        PEEL_PATH(18,14,18,20);
        PEEL_PATH(15,17,21,17);
        PEEL_PATH(20,2,22,4);
        break;
    case MARK_GRAPH:
        PEEL_PATH(2,12,6,12,10,3,14,21,18,10,20,12,22,12);
        break;
    case MARK_AUDIO:
        PEEL_PATH(3,10,3,14);
        PEEL_PATH(7,5,7,19);
        PEEL_PATH(12,2,12,22);
        PEEL_PATH(17,7,17,17);
        PEEL_PATH(21,10,21,14);
        break;
    case MARK_UPDATE:
        PEEL_PATH(3,10,4,7,7,4,12,3,17,4,21,8);
        PEEL_PATH(21,3,21,8,16,8);
        PEEL_PATH(21,14,20,17,17,20,12,21,7,20,3,16);
        PEEL_PATH(3,21,3,16,8,16);
        PEEL_PATH(12,9,12,15);
        PEEL_PATH(9,12,12,9,15,12);
        break;
    case MARK_NOTES:
        PEEL_BOX(4,2,20,22,2);
        PEEL_PATH(8,7,16,7);
        PEEL_PATH(8,12,16,12);
        PEEL_PATH(8,17,12,17);
        break;
    case MARK_LAYOUT:
        PEEL_BOX(2,3,22,21,3);
        PEEL_PATH(2,9,22,9);
        PEEL_PATH(10,9,10,21);
        break;
    case MARK_RESUME:
        PEEL_PATH(2,4,2,9,7,9);
        PEEL_PATH(2,9,5,5,9,3,15,3,19,6,21,10,21,14,19,18,15,21,9,21,5,19,3,16);
        PEEL_PATH(10,8,16,12,10,16,10,8);
        break;
    case MARK_RESTART:
        PEEL_PATH(21,3,21,9,15,9);
        PEEL_PATH(21,9,17,5,12,3,7,5,4,9,3,13,5,18,9,21,14,21,18,19,21,15);
        break;
    case MARK_UNDO:
        PEEL_PATH(9,4,2,11,9,18);
        PEEL_PATH(3,11,15,11,19,12,21,15,21,20);
        break;
    case MARK_SHIELD:
        PEEL_PATH(3,6,12,2,21,6,21,11,19,16,16,19,12,22,8,19,5,16,3,11,3,6);
        PEEL_PATH(8,12,11,15,16,9);
        break;
    case MARK_EXPORT:
        PEEL_PATH(3,14,3,19,5,21,19,21,21,19,21,14);
        PEEL_PATH(12,16,12,3);
        PEEL_PATH(6,9,12,3,18,9);
        break;
    case MARK_NO_MODS:
        PEEL_PATH(3,3,21,21);
        PEEL_PATH(8,3,16,3,16,8,19,8,21,10,21,13,19,15);
        PEEL_PATH(3,8,3,20,14,20);
        break;
    case MARK_ERASE:
        PEEL_PATH(3,6,21,6);
        PEEL_PATH(9,6,9,3,15,3,15,6);
        PEEL_PATH(5,6,6,21,18,21,19,6);
        PEEL_PATH(10,10,10,17);
        PEEL_PATH(14,10,14,17);
        break;
    case MARK_APPLY:
        PEEL_RING(12,12,9.5);
        PEEL_PATH(7,12,11,16,17,9);
        break;
    case MARK_ERASE_ALL:
        PEEL_PATH(6,9,22,9);
        PEEL_PATH(12,9,12,6,16,6,16,9);
        PEEL_PATH(8,9,9,22,19,22,20,9);
        PEEL_PATH(3,13,2,5,7,5,7,2,12,2);
        break;
    case MARK_LIBRARY:
        PEEL_BOX(3,3,7,21,1);
        PEEL_PATH(11,3,11,21);
        PEEL_PATH(15,5,18,4,22,20,19,21,15,5);
        break;
    case MARK_CACHE_ALL:
        PEEL_BOX(3,4,17,17,2);
        PEEL_PATH(3,10,17,10);
        PEEL_DOT(13,7);
        PEEL_DOT(13,14);
        PEEL_PATH(7,21,19,21,21,19,21,9);
        break;
    case MARK_STYLUS:
        PEEL_PATH(4,15,16,3,18,2,22,6,21,8,9,20,2,22,4,15);
        PEEL_PATH(5,15,9,19);
        PEEL_PATH(14,6,18,10);
        break;
    case MARK_BACKUP:
        PEEL_PATH(3,7,7,7,7,3,12,3);
        PEEL_PATH(16,3,21,3,21,20,3,20,3,7);
        PEEL_PATH(12,17,12,9);
        PEEL_PATH(8,13,12,9,16,13);
        break;
    case MARK_RECONNECT:
        PEEL_PATH(3,13,3,5,21,5,21,13);
        PEEL_PATH(7,17,17,17);
        PEEL_PATH(7,14,4,17,7,20);
        PEEL_PATH(17,14,20,17,17,20);
        break;
    case MARK_SPEED:
        PEEL_PATH(2,8,8,8);
        PEEL_PATH(2,16,8,16);
        PEEL_PATH(5,12,13,12);
        PEEL_PATH(13,4,21,12,13,20);
        break;
    case MARK_ANIMATIONS:
        PEEL_PATH(3,6,3,18);
        PEEL_PATH(7,4,7,20);
        PEEL_PATH(11,3,22,12,11,21,11,3);
        break;
    case MARK_FIND:
        PEEL_RING(10,10,7.5);
        PEEL_PATH(16,16,22,22);
        PEEL_PATH(7,10,9,12,13,8);
        break;
    case MARK_POWER:
        PEEL_PATH(12,2,12,12);
        PEEL_PATH(7,5,4,8,3,12,4,16,7,20,12,22,17,20,20,16,21,12,20,8,17,5);
        break;
    case MARK_PREVIEW:
        PEEL_PATH(8,3,16,3);
        PEEL_PATH(10,3,10,9,3,19,4,21,20,21,21,19,14,9,14,3);
        PEEL_PATH(7,14,17,14);
        PEEL_DOT(11,17);
        break;
    case MARK_DOWNLOAD:
        PEEL_PATH(12,2,12,14);
        PEEL_PATH(7,9,12,14,17,9);
        PEEL_PATH(3,20,21,20);
        break;
    case MARK_LOCK:
        PEEL_BOX(4,10,20,21,2);
        PEEL_PATH(7,10,7,6,9,3,12,2,15,3,17,6,17,10);
        PEEL_PATH(12,15,12,17);
        break;
    case MARK_TOP_LIGHT:
    case MARK_BOTTOM_LIGHT:
        PEEL_BOX(3,2,21,11,2); PEEL_BOX(3,13,21,22,2);
        if(kind==MARK_TOP_LIGHT) {
            PEEL_RING(12,6.5,2); PEEL_DOT(6,6.5); PEEL_DOT(18,6.5);
        } else {
            PEEL_RING(12,17.5,2); PEEL_DOT(6,17.5); PEEL_DOT(18,17.5);
        }
        break;
    case MARK_ALIGN_TOP:
        PEEL_PATH(3,3,21,3); PEEL_BOX(5,7,19,20,2);
        PEEL_PATH(9,14,12,11,15,14); PEEL_PATH(12,11,12,17); break;
    case MARK_SWAP_SCREENS:
        PEEL_BOX(2,3,14,11,2); PEEL_BOX(2,13,14,21,2);
        PEEL_PATH(19,4,19,20); PEEL_PATH(16,7,19,4,22,7); PEEL_PATH(16,17,19,20,22,17); break;
    case MARK_WALLPAPER:
        PEEL_BOX(2,4,22,20,3); PEEL_RING(8,10,2);
        PEEL_PATH(3,17,8,14,11,17,16,11,22,17); break;
    case MARK_MEMBER:
        PEEL_RING(12,7,4); PEEL_PATH(4,21,4,18,7,15,12,14,17,15,20,18,20,21); break;
    case MARK_HOST:
        PEEL_PATH(2,11,12,3,22,11); PEEL_PATH(5,10,5,21,19,21,19,10);
        PEEL_PATH(9,14,15,14); PEEL_PATH(12,11,12,17); break;
    case MARK_JOIN:
        PEEL_PATH(11,3,20,3,20,21,11,21); PEEL_PATH(3,12,15,12);
        PEEL_PATH(10,7,15,12,10,17); break;
    case MARK_RECORD:
        PEEL_RING(12,12,9); PEEL_RING(12,12,4); PEEL_RING(12,12,2); break;
    case MARK_VIDEO:
        PEEL_BOX(2,6,15,18,2); PEEL_PATH(15,10,22,6,22,18,15,14); break;
    case MARK_CAMERA:
        PEEL_PATH(2,7,7,7,9,4,15,4,17,7,22,7,22,20,2,20,2,7);
        PEEL_RING(12,13,4); PEEL_DOT(19,10); break;
    case MARK_TAG:
        PEEL_PATH(3,3,12,3,22,13,13,22,3,12,3,3);
        PEEL_RING(8,8,2); break;
    case MARK_TROPHY:
        PEEL_PATH(7,3,17,3,17,9,15,13,12,14,9,13,7,9,7,3);
        PEEL_PATH(7,5,3,5,3,8,5,10,7,10); PEEL_PATH(17,5,21,5,21,8,19,10,17,10);
        PEEL_PATH(12,14,12,18); PEEL_PATH(7,21,8,18,16,18,17,21,7,21); break;
    case MARK_LOWER_AUTO:
        PEEL_BOX(3,2,21,10,2);
        PEEL_PATH(7,14,3,18,7,22);
        PEEL_PATH(17,14,21,18,17,22);
        PEEL_PATH(3,18,21,18);
        break;
    case MARK_DUAL_AUTO:
        PEEL_PATH(7,2,3,6,7,10);
        PEEL_PATH(17,2,21,6,17,10);
        PEEL_PATH(3,6,21,6);
        PEEL_PATH(7,14,3,18,7,22);
        PEEL_PATH(17,14,21,18,17,22);
        PEEL_PATH(3,18,21,18);
        break;
    }
#undef PEEL_PATH
#undef PEEL_BOX
#undef PEEL_RING
#undef PEEL_DOT
}
static inline void peel_mark(uint32_t* dst,int stride,int size,int kind,uint32_t rgb) {
    if(!dst || size<1 || stride<size || kind<0 || kind>=MARK_COUNT)return;
    struct PeelInk m;
    m.scale=size/24.f;
    m.pen=fmaxf(.76f,m.scale*(size>=64?.9f:1.08f));
    for(m.oy=0;m.oy<size;m.oy+=32)for(m.ox=0;m.ox<size;m.ox+=256) {
        m.width=size-m.ox>256?256:size-m.ox;
        m.height=size-m.oy>32?32:size-m.oy;
        memset(m.alpha,0,m.width*m.height);
        peel_outline(&m,kind);
        for(int y=0;y<m.height;++y)for(int x=0;x<m.width;++x) {
            unsigned a=m.alpha[y*m.width+x];
            if(!a)continue;
            uint32_t* q=dst+(m.oy+y)*stride+m.ox+x;
            uint32_t color=0;
            for(int shift=0;shift<24;shift+=8)
                color|=((((rgb>>shift)&255)*a+((*q>>shift)&255)*(255-a)+127)/255)<<shift;
            *q=color;
        }
    }
}

// A moving underline and row cursor occupy the empty gutters. No full-screen copies.
struct PeelMotion {
    int fromX,fromY,toX,toY;
    int64_t start;
    int initialized;
};
static inline int peel_position(int a,int b,int64_t elapsed) {
    if (elapsed<=0) return a;
    if (elapsed>=140) return b;
    double u=(140-elapsed)/140.;
    return b+(int)lround((a-b)*u*u*u);
}
static inline void peel_aim(struct PeelMotion* m,int x,int y,int64_t now,int animate) {
    if (!animate) m->initialized=0;
    if (m->initialized && x==m->toX && y==m->toY) return;
    m->fromX=m->initialized?peel_position(m->fromX,m->toX,now-m->start):x;
    // The filled selection changes immediately. Its left marker must never
    // spend even one refresh on the old row. Only tabs slide horizontally.
    m->fromY=y;
    m->toX=x; m->toY=y; m->start=now; m->initialized=1;
}
static inline int peel_moving(const struct PeelMotion* m,int64_t now) {
    return m->initialized && (m->fromX!=m->toX || m->fromY!=m->toY) && now-m->start<140;
}
