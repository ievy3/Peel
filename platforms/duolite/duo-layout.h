// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

struct duo_rect { int x,y,w,h; };
static inline struct duo_rect duo_fit(int w,int h,int sw,int sh,int fill,int edge) {
    int dw=w,dh=h;
    if(!fill) {
        if((int64_t)w*sh>(int64_t)h*sw) dw=(int)((int64_t)h*sw/sh);
        else dh=(int)((int64_t)w*sh/sw);
    }
    return (struct duo_rect){(w-dw)/2,edge==1?0:edge==2?h-dh:(h-dh)/2,dw,dh};
}
static inline struct duo_rect duo_native(struct duo_rect r,int width,int rotate) {
    if(!rotate)return r;
    return (struct duo_rect){r.y,width-r.x-r.w,r.h,r.w};
}
// Input rows are in display order. Vulkan writes RGBA, menus use XRGB.
static inline void duo_copy(uint32_t* dest,int pitch,int w,int h,int rotate,
        const uint32_t* src,int stride,struct duo_rect from,struct duo_rect to,
        int rgba,uint32_t background) {
    struct duo_rect r=duo_native(to,w,rotate);
    const int cols=rotate?h:w,rows=rotate?w:h;
    // The two native modes have 1080 and 1280 columns. Map pixel centres
    // once per column, keeping divisions out of the full-resolution copy.
    ptrdiff_t offset[1920];
    if(r.w<=0 || r.h<=0 || r.w>1920 || r.x<0 || r.x+r.w>cols)return;
    for(int x=0;x<r.w;x++) {
        int index=(2*x+1)*(rotate?from.h:from.w)/(2*r.w);
        offset[x]=rotate?(ptrdiff_t)(from.y+index)*stride:from.x+index;
    }
    for(int y=0;y<rows;y++) {
        uint32_t* row=dest+(size_t)y*pitch;
        if(y<r.y || y>=r.y+r.h) {
            for(int x=0;x<cols;x++) row[x]=background;
            continue;
        }
        for(int x=0;x<r.x;x++)row[x]=background;
        int pos=rotate?r.h-1-y+r.y:y-r.y;
        int index=(2*pos+1)*(rotate?from.w:from.h)/(2*r.h);
        const uint32_t *line=src+(rotate?from.x+index:(ptrdiff_t)(from.y+index)*stride);
        for(int x=0;x<r.w;x++) {
            uint32_t px=line[offset[x]];
            row[x+r.x]=rgba?((px&255)<<16)|(px&0xff00)|((px>>16)&255):px;
        }
        for(int x=r.x+r.w;x<cols;x++)row[x]=background;
    }
}
// The rotated upper panel: puts what the page has on top of its plain backdrop over the picture.
static inline void duo_overlay(uint32_t *dest,int pitch,int w,const uint32_t *page,int stride,
        const uint32_t *plain,int plain_stride,struct duo_rect from,struct duo_rect to) {
    struct duo_rect r=duo_native(to,w,1);
    for(int y=0;y<r.h;y++) {
        int x=from.x+(2*(r.h-1-y)+1)*from.w/(2*r.h);
        uint32_t *row=dest+(size_t)(r.y+y)*pitch+r.x;
        for(int i=0;i<r.w;i++) {
            int line=from.y+(2*i+1)*from.h/(2*r.w);
            uint32_t px=page[(size_t)line*stride+x];
            if(px!=plain[(size_t)line*plain_stride+x])row[i]=px;
        }
    }
}
// Carries the outer columns of the page on to the sides of the rotated panel.
static inline void duo_sides(uint32_t *dest,int pitch,int w,int h,const uint32_t *page,int stride,
        struct duo_rect from,struct duo_rect to) {
    struct duo_rect r=duo_native(to,w,1);
    uint32_t line[1920];
    if(r.x || r.w!=h || h>1920)return;
    for(int side=0;side<2;side++) {
        int x=side?from.x:from.x+from.w-1;
        for(int i=0;i<h;i++)line[i]=page[(size_t)(from.y+(2*i+1)*from.h/(2*h))*stride+x];
        for(int y=side?r.y+r.h:0;y<(side?w:r.y);y++)
            memcpy(dest+(size_t)y*pitch,line,(size_t)h*sizeof(*line));
    }
}
int duo_sync_setup(void *display,void *(*lookup)(const char *));
int duo_draw_fence(void *display);
void duo_margins_reset(void);
int duo_wait_fence(void *display,int fd);
void *duo_import(void *(*create)(void*,void*,unsigned,void*,const int*),
                 void (*bind)(unsigned,void*),void *display,int fd,int w,int h,int stride,unsigned *tex);
void duo_draw(unsigned texture,unsigned frame,int width,int height,int rotated,
              struct duo_rect from,struct duo_rect to,int fw,int fh,uint32_t bg);

void duo_draw_dma(unsigned texture,unsigned frame,int width,int height,int rotated,
                  struct duo_rect from,struct duo_rect to,uint32_t bg);
