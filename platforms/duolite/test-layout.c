// SPDX-License-Identifier: GPL-3.0-or-later
// Where each game picture lands and how touches map back. verify.sh includes the production code.
#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include "duo-layout.h"
enum { PW=1280, PH=960, EDGE_CENTER=0 };
enum { FIT_ASPECT, FIT_STRETCH, FIT_CROP, FIT_HALF, FIT_16_10, FIT_N };
static struct { struct { int hdisplay,vdisplay; } mode; } scr[2]={{{1080,1920}},{{1280,960}}};
static int fit_mode,top_edge,screens_swapped;
static int t_x,t_y,t_minx,t_miny,t_maxx=1279,t_maxy=959;
static struct { int x,y,minx,miny,maxx,maxy; } top_touch={.maxx=1079,.maxy=1919};
static int top_touch_active(void) { return screens_swapped; }
static pthread_mutex_t mx=PTHREAD_MUTEX_INITIALIZER;
static int want_swap,held;
static void touch_hold(void) { ++held; }
#define say(...) ((void)0)
#include "duo-swap.h"
static void screen_rect(int s,int *x,int *y,int *w,int *h) {
    *x=s?40:0; *y=s?240:0; *w=s?320:400; *h=240;
}
#include "layout.inc"
#include "duo-touch.h"
static void at(int image,int s,int x,int y,int w,int h) {
    struct duo_rect from,to;
    duo_source_rect(image,s,&from,&to);
    assert(to.x==x && to.y==y && to.w==w && to.h==h);
    if(image)assert(from.x==40 && from.y==240 && from.w==320 && from.h==240);
}
static void touch(int px,int py,double x,double y) {
    double fx,fy;
    top_touch.x=py;top_touch.y=1919-px;
    assert(touch_frame(&fx,&fy) && fabs(fx-x)<1 && fabs(fy-y)<1);
}
int main(void) {
    // The usual order: the touch picture fills the lower panel whatever the fit is.
    for(fit_mode=0;fit_mode<FIT_N;fit_mode++)at(1,1,0,0,1280,960);
    fit_mode=FIT_ASPECT;at(0,0,60,0,1800,1080);
    fit_mode=FIT_STRETCH;at(0,0,0,0,1920,1080);
    // Swapped: the touch picture follows the fit, but is never cropped.
    screens_swapped=1;
    fit_mode=FIT_STRETCH;at(1,0,0,0,1920,1080);at(0,1,0,0,1280,960);
    touch(0,0,40,240);touch(1919,1079,359,479);touch(960,540,200,360);touch(240,540,80,360);
    fit_mode=FIT_16_10;at(1,0,96,0,1728,1080);
    touch(96,0,40,240);touch(1823,1079,359,479);touch(0,540,40,360);
    int whole[]={FIT_ASPECT,FIT_CROP,FIT_HALF};
    for(int i=0;i<3;i++) {
        fit_mode=whole[i];at(1,0,240,0,1440,1080);
        touch(240,0,40,240);touch(1679,1079,359,479);touch(960,540,200,360);
    }
    // The swap button trades the panels once per press, starting from what the menu chose.
    fit_mode=FIT_ASPECT;want_swap=1;
    swap_button(0);swap_button(1);swap_button(1);
    assert(!screens_swapped && !want_swap && held==1);
    at(1,1,0,0,1280,960);at(0,0,60,0,1800,1080);
    swap_button(0);assert(!screens_swapped);
    swap_button(1);assert(screens_swapped && want_swap && held==2);
    at(0,1,0,96,1280,768);at(1,0,240,0,1440,1080);
    puts("PASS game pictures and touches on both panels, normal and swapped");
}
