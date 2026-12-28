// SPDX-License-Identifier: GPL-3.0-or-later
// Drive the real menu compositor with padded rows and a blocking KMS stand-in.
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "duo-layout.h"

enum { PW=1280, PH=960, FW=400, FH=480, m_pitch=1296 };
static uint32_t m_px[2*PH*m_pitch];
static int vk_direct, modeset_done=1;
struct buf { uint32_t *map, stride, fb; };
struct duo_surface { struct buf gl; };
static struct duo_surface duo_menu[2][2];
static uint32_t upper[2][1920][1088], lower[2][960][1296];
static unsigned active[2], reject, commits;
static int duo_width(int s){return s ? PW : 1920;}
static int duo_height(int s){return s ? PH : 1080;}
static void screen_rect(int s,int *x,int *y,int *w,int *h) {
    *x=s?40:0; *y=s?240:0; *w=s?320:400; *h=240;
}
static struct { const unsigned char *frame; const uint32_t *plain; } menu_scene;
static uint32_t scene_frame[FH*FW], scene_plain[2*PH*PW];
static void duo_source_rect(int image,int s,struct duo_rect *from,struct duo_rect *to) {
    screen_rect(image,&from->x,&from->y,&from->w,&from->h);
    *to=duo_fit(duo_width(s),duo_height(s),from->w,from->h,0,0);
}
static uint32_t duo_background(int image) { (void)image; return 0x102030; }
static void duo_allocate(struct duo_surface *dst,int s,int software) {
    int i=(int)(dst-duo_menu[s]);
    assert(software && (i==0 || i==1));
    assert(active[s]!=1u+2*s+i);
    dst->gl=(struct buf){s?lower[i][0]:upper[i][0],s?1296*4:1088*4,1u+2*s+i};
}
static int duo_pair(uint32_t top,uint32_t bottom,unsigned flags) {
    assert(!flags && bottom && bottom!=active[1]);
    assert(!top || top!=active[0]);
    if(reject)return -1;
    if(top)active[0]=top;
    active[1]=bottom;
    ++commits;
    return 0;
}
#define say(...) ((void)0)
#include "duo-menu-scanout.h"

// What the player sees at x, y of the upper panel
static uint32_t seen(int x,int y) { return upper[duo_menu_front[0]][1919-x][y]; }

int main(void) {
    _Static_assert(PW*9/8==1440,"page width on the upper panel");
    for(int y=0;y<2*PH;y++)for(int x=0;x<PW;x++)
        m_px[y*m_pitch+x]=y*PW+x+1;
    assert(platform_menu_present(1,0,0)==0);
    unsigned top=active[0],bottom=active[1];
    assert(top && bottom && commits==1);
    uint32_t *old=lower[duo_menu_front[1]][0];
    assert(*old==m_px[PH*m_pitch] && !old[PW]);
    m_px[PH*m_pitch]=0xf01234;
    assert(platform_menu_present(1,1,1)==0);
    assert(active[0]==top && active[1]!=bottom && commits==2);
    assert(*old!=0xf01234 && lower[duo_menu_front[1]][0][0]==0xf01234);
    assert(lower[duo_menu_front[1]][PH-1][PW-1]==m_px[(2*PH-1)*m_pitch+PW-1]);
    reject=1;
    assert(platform_menu_present(1,1,0)!=0);
    assert(active[0]==top && active[1]!=bottom && commits==2);
    reject=0;
    assert(platform_menu_present(1,1,0)==0);
    assert(active[0]!=top && active[1]==bottom && commits==3);
    assert(platform_menu_present(0,0,0)==0);
    vk_direct=1;
    assert(platform_menu_present(0,1,0)==0);
    assert(commits==5);
    // The paused game fills the panel as it did in play, and only the text comes from the page
    for(int y=0;y<FH;y++)for(int x=0;x<FW;x++)scene_frame[(FH-1-y)*FW+x]=(uint32_t)(y<<8|(x&255));
    for(int y=0;y<2*PH;y++)for(int x=0;x<PW;x++)
        m_px[y*m_pitch+x]=scene_plain[y*PW+x]=0x111111;
    for(int y=100;y<140;y++)for(int x=600;x<700;x++)m_px[y*m_pitch+x]=0xabcdef;
    menu_scene.frame=(const unsigned char*)scene_frame; menu_scene.plain=scene_plain;
    assert(platform_menu_present(1,1,0)==0);
    // 400x240 in 1920x1080 is 1800x1080 from column 60; red and blue change places
    assert(seen(59,500)==0x102030 && seen(1860,500)==0x102030);
    assert(seen(60,0)==0 && seen(60,1079)==(239u<<8));
    assert(seen(60+100*9/2,45*9/2)==(100u<<16|45u<<8));
    // The page is 1440x1080 from column 240
    assert(seen(240+650*9/8,120*9/8)==0xabcdef && seen(240+590*9/8,120*9/8)!=0xabcdef);
    // Without a frame the page's own backdrop runs on to the edges
    menu_scene.frame=NULL;
    m_px[500*m_pitch]=0x55; m_px[500*m_pitch+PW-1]=0x66;
    assert(platform_menu_present(1,1,0)==0);
    assert(seen(0,563)==0x55 && seen(239,563)==0x55 && seen(1919,563)==0x66 && seen(1680,563)==0x66);
    assert(seen(0,0)==0x111111 && seen(960,120*9/8)==0xabcdef);
    puts("PASS menu scanout, pitch, lower-only updates, rejected flip, classic paths");
}
