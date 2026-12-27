// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_paths.h"
#include <png.h>
#include <sys/stat.h>
#ifndef PEEL_LAYOUT_ROOT
#define PEEL_LAYOUT_ROOT PEEL_DATA_ROOT
#endif
#define PANEL_PNG PEEL_LAYOUT_ROOT "/background.png"
#define PANEL_CONF PEEL_LAYOUT_ROOT "/display.conf"
// top_edge: 0 center, 1 top, 2 bottom. top_art: one of the borders below.
// display.conf keeps the first two numbers readable for earlier versions, which see any
// new value as centered or off.
enum { EDGE_CENTER, EDGE_TOP, EDGE_BOTTOM, EDGE_N };
enum { BORDER_OFF, BORDER_PNG, BORDER_GRAY, BORDER_NAVY, BORDER_CREAM, BORDER_ORANGE, BORDER_N };
static const uint32_t border_rgb[BORDER_N]={0,0,0x7c818c,0x1f3a63,0xece2cf,0xe9812c};
static int top_edge,top_art,want_swap,layout_dirty,layout_version;
static int art_checked,art_width,art_height;
static unsigned art_fb,art_tex;

static int edge_y(int h) { return top_edge==EDGE_TOP?0:top_edge==EDGE_BOTTOM?PH-h:(PH-h)/2; }
static int border_on(void) { return top_art>BORDER_PNG || (top_art==BORDER_PNG && art_fb); }

static int layout_save(int edge,int art,int swap) {
    FILE *f=fopen(PANEL_CONF ".new","w");
    if(!f) return 0;
    int ok=fprintf(f,"%d %d %d\n",edge,art,!!swap)>0;
    if(fclose(f) || !ok || rename(PANEL_CONF ".new",PANEL_CONF)) {
        unlink(PANEL_CONF ".new");
        return 0;
    }
    pthread_mutex_lock(&mx);
    top_edge=edge; top_art=art; want_swap=!!swap; need_rects=1;
    layout_dirty=1; layout_version++;
    pthread_mutex_unlock(&mx);
    return 1;
}

// At most one decoded image per game. No file I/O or texture upload in the
// frame loop. A failed decode keeps the original scanout path.
static unsigned char *art_decode(void) {
    struct stat st;
    if(stat(PANEL_PNG,&st) || !S_ISREG(st.st_mode) || st.st_size>8*1024*1024) return NULL;
    png_image img={.version=PNG_IMAGE_VERSION};
    unsigned char *data=NULL;
    if(png_image_begin_read_from_file(&img,PANEL_PNG) && img.width<=2048 &&
       img.height<=2048 && img.width*img.height<=2097152) {
        img.format=PNG_FORMAT_RGBA;
        data=malloc(PNG_IMAGE_SIZE(img));
        if(data && png_image_finish_read(&img,NULL,data,0,NULL)) {
            art_width=img.width; art_height=img.height;
            for(unsigned i=0;i<img.width*img.height;i++) {
                unsigned char *px=data+i*4;
                for(int c=0;c<3;c++) px[c]=(px[c]*px[3]+127)/255;
                px[3]=255;
            }
        } else { free(data); data=NULL; }
    }
    png_image_free(&img);
    return data;
}

static void layout_read(void) {
    FILE *f=fopen(PANEL_CONF,"r");
    if(!f) return;
    int edge,art,swap=0;
    if(fscanf(f,"%d %d %d",&edge,&art,&swap)>=2) {
        top_edge=edge>0 && edge<EDGE_N?edge:EDGE_CENTER;
        top_art=art>0 && art<BORDER_N?art:BORDER_OFF;
        want_swap=swap==1;
    }
    fclose(f);
}
static void border_load(void) {
    if(vk_direct) return;
    if(top_art!=BORDER_PNG) {
        if(art_fb) { glDeleteFramebuffers(1,&art_fb); glDeleteTextures(1,&art_tex); art_fb=art_tex=0; }
        return;
    }
    if(art_fb) return;
    unsigned char *data=art_decode();
    if(!data) return;
    int tex,read,draw,pbo,values[4];
    unsigned props[]={0x0CF5,0x0CF2,0x0CF3,0x0CF4};
    glGetIntegerv(0x8069,&tex);
    glGetIntegerv(0x8CAA,&read); glGetIntegerv(0x8CA6,&draw);
    glGetIntegerv(0x88EF,&pbo); glBindBuffer(0x88EC,0);
    for(int i=0;i<4;i++) { glGetIntegerv(props[i],&values[i]); glPixelStorei(props[i],i?0:4); }
    glGenTextures(1,&art_tex); glBindTexture(0x0DE1,art_tex);
    glTexParameteri(0x0DE1,0x2801,0x2601);
    glTexImage2D(0x0DE1,0,0x8058,art_width,art_height,0,0x1908,0x1401,data);
    free(data);
    glGenFramebuffers(1,&art_fb);
    glBindFramebuffer(0x8D40,art_fb);
    glFramebufferTexture2D(0x8D40,0x8CE0,0x0DE1,art_tex,0);
    if(!art_fb || !art_tex || glCheckFramebufferStatus(0x8D40)!=0x8CD5) {
        glDeleteFramebuffers(1,&art_fb); glDeleteTextures(1,&art_tex);
        art_fb=art_tex=0;
    }
    glBindFramebuffer(0x8CA8,read); glBindFramebuffer(0x8CA9,draw);
    glBindTexture(0x0DE1,tex);
    glBindBuffer(0x88EC,pbo);
    for(int i=0;i<4;i++) glPixelStorei(props[i],values[i]);
}
static void layout_init(void) {
    if(art_checked) return;
    art_checked=1;
    layout_read();
    border_load();
}
// The menu skips the game rows. KMS can reuse one full image across fit changes.
static int border_paint(uint32_t *dst,size_t stride,int dy,int dh) {
    if(!top_art || dh>=PH) return 0;
    unsigned char *art=top_art==BORDER_PNG?art_decode():NULL;
    if(top_art==BORDER_PNG && !art) return 0;
    for(int y=0;y<PH;y++) {
        if(y==dy) y+=dh;
        if(y>=PH) break;
        for(int x=0;x<PW;x++) {
            const unsigned char *p=art?art+4*((size_t)(y*art_height/PH)*art_width+x*art_width/PW):NULL;
            dst[(size_t)y*stride+x]=p?(uint32_t)p[0]<<16|p[1]<<8|p[2]:border_rgb[top_art];
        }
    }
    free(art);
    return 1;
}
static void border_preview(uint32_t *dst,int dy,int dh) {
    border_paint(dst,PW,dy,dh);
}
