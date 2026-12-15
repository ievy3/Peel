// SPDX-License-Identifier: GPL-3.0-or-later
// Both menus draw the same 24-unit glyphs at panel resolution.
#pragma once
#include <math.h>
#include <stdint.h>
enum PeelMark { MARK_CLOCK, MARK_COMPARE, MARK_SPARK, MARK_SCREENS, MARK_PAUSE, MARK_SLIDERS,
    MARK_CUBE, MARK_PLAY, MARK_SPEED, MARK_CHECK, MARK_TIME, MARK_EYE, MARK_PIN, MARK_LIST,
    MARK_FOLDER, MARK_DOWNLOAD, MARK_SAVE, MARK_AUDIO, MARK_LAYERS, MARK_CHIP, MARK_GRAPH };

static inline void peel_mark(uint32_t* dst,int stride,int size,int kind,uint32_t rgb) {
    // Groups of four are line endpoints. A zero length line makes a dot.
    static const unsigned char paths[][41]={
        {2,7,7,7, 2,7,2,2, 12,7,12,12, 12,12,16,14},
        {3,7,20,7, 16,3,20,7, 20,7,16,11, 21,17,4,17, 8,13,4,17, 4,17,8,21},
        {10,3,13,10, 13,10,20,13, 20,13,13,16, 13,16,10,23, 10,23,7,16, 7,16,1,13, 1,13,7,10, 7,10,10,3, 17,4,23,4, 20,1,20,7},
        {2,3,22,3, 22,3,22,11, 22,11,2,11, 2,11,2,3, 5,15,19,15, 19,15,19,22, 19,22,5,22, 5,22,5,15},
        {8,5,8,19, 16,5,16,19},
        {2,5,22,5, 2,12,22,12, 2,19,22,19, 8,3,8,7, 16,10,16,14, 10,17,10,21},
        {12,2,21,7, 21,7,21,17, 21,17,12,22, 12,22,3,17, 3,17,3,7, 3,7,12,2, 3,7,12,12, 12,12,21,7, 12,12,12,22},
        {6,3,20,12, 20,12,6,21, 6,21,6,3},
        {3,18,21,18, 12,14,17,8},
        {3,12,9,18, 9,18,21,5},
        {9,2,15,2, 12,2,12,5, 12,9,12,14, 19,6,21,4},
        {2,12,7,6, 7,6,17,6, 17,6,22,12, 22,12,17,18, 17,18,7,18, 7,18,2,12},
        {5,3,19,3, 19,3,19,21, 19,21,12,16, 12,16,5,21, 5,21,5,3},
        {4,4,20,4, 4,12,20,12, 4,20,20,20},
        {2,5,10,5, 10,5,13,8, 13,8,22,8, 22,8,22,20, 22,20,2,20, 2,20,2,5, 2,11,22,11},
        {12,2,12,15, 6,10,12,16, 12,16,18,10, 3,16,3,21, 3,21,21,21, 21,21,21,16},
        {4,3,16,3, 16,3,21,8, 21,8,21,21, 21,21,4,21, 4,21,4,3, 8,3,8,9, 8,9,15,9, 8,21,8,14, 8,14,17,14, 17,14,17,21},
        {3,10,3,14, 7,5,7,19, 12,2,12,22, 17,7,17,17, 21,9,21,15},
        {2,8,12,3, 12,3,22,8, 22,8,12,13, 12,13,2,8, 2,13,12,18, 12,18,22,13, 2,17,12,22, 12,22,22,17},
        {5,5,19,5, 19,5,19,19, 19,19,5,19, 5,19,5,5, 9,2,9,5, 15,2,15,5, 9,19,9,22, 15,19,15,22, 9,12,15,12},
        {2,13,6,13, 6,13,10,4, 10,4,14,20, 14,20,18,10, 18,10,22,10}
    };
    if (kind<0 || kind>MARK_GRAPH || size<=0) return;
    float unit=24.f/size;
    for (int y=0;y<size;++y) for (int x=0;x<size;++x) {
        float a=(x+.5f)*unit,b=(y+.5f)*unit;
        float dist=100.f;
        if (kind==MARK_CLOCK && !(a<5 && b>7 && b<11)) dist=fabsf(hypotf(a-12,b-12)-9.5f);
        if (kind==MARK_TIME) dist=fabsf(hypotf(a-12,b-13.5f)-8.5f);
        if (kind==MARK_SPEED && b<=18) dist=fabsf(hypotf(a-12,b-14)-9.5f);
        if (kind==MARK_EYE) dist=fabsf(hypotf(a-12,b-12)-2.5f);
        for (const unsigned char* p=paths[kind];p[0];p+=4) {
            float dx=p[2]-p[0],dy=p[3]-p[1],vx=a-p[0],vy=b-p[1];
            float t=fminf(1,fmaxf(0,(vx*dx+vy*dy)/fmaxf(1,dx*dx+dy*dy)));
            dist=fminf(dist,hypotf(vx-dx*t,vy-dy*t));
        }
        int alpha=(int)(255*fminf(1,fmaxf(0,.5f+((kind==MARK_PAUSE?2.f:1.17f)-dist)/unit)));
        if (!alpha) continue;
        uint32_t* q=dst+y*stride+x;
        uint32_t color=0;
        for (int shift=0;shift<24;shift+=8)
            color|=((((rgb>>shift)&255)*alpha+((*q>>shift)&255)*(255-alpha)+127)/255)<<shift;
        *q=color;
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
static inline void peel_aim(struct PeelMotion* m,int x,int y,int64_t now) {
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
