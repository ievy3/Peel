// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_paths.h"
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define PEEL_STICK_PATH PEEL_DATA_ROOT "/stick.conf"
#ifndef PEEL_STICK_PAD
#define PEEL_STICK_PAD "retrogame_joypad"
#endif

// Unknown boards retain their existing layout and input behavior.
enum { STICK_UNKNOWN, STICK_RGDS, STICK_PLUS };
#ifdef PEEL_DUOLITE
enum { STICK_DUOLITE = STICK_PLUS + 1 };
#endif
static inline int stick_board(void) {
#ifdef PEEL_DUOLITE
    // The Duo Lite launcher checks the board, including device-tree-only boots.
    return STICK_DUOLITE;
#else
    char id[32]={0};
    FILE *fp=fopen("/etc/banana/board","r");
    if (!fp) return STICK_UNKNOWN;
    int ok=fscanf(fp,"%31s",id)==1;
    fclose(fp);
    if (ok && !strcmp(id,"rgds-plus")) return STICK_PLUS;
    if (ok && !strcmp(id,"rgds")) return STICK_RGDS;
    return STICK_UNKNOWN;
#endif
}

struct stick_axis {
    int min, max, center, low, high;
};

static inline int stick_range_ok(struct stick_axis s) {
    return s.min >= -1000000 && s.max <= 1000000 && s.max-s.min >= 64;
}
static inline int stick_center_ok(struct stick_axis s) {
    if (!stick_range_ok(s)) return 0;
    int margin=(s.max-s.min)*2/5;
    return s.center>=s.min+margin && s.center<=s.max-margin;
}
static inline int stick_axis_ok(struct stick_axis s) {
    if (!stick_center_ok(s) || s.low<s.min || s.high>s.max ||
        s.low>=s.center || s.high<=s.center) return 0;
    return (s.center-s.low)*10 >= (s.center-s.min)*6 &&
           (s.high-s.center)*10 >= (s.max-s.center)*6;
}
static inline int16_t stick_scale(struct stick_axis s,int raw,int calibrated) {
    double mid=((double)s.min+s.max)*0.5, span=s.max-mid;
    if (calibrated) {
        mid=s.center;
        // Allow for small differences between successive trips to the edge.
        span=(raw<mid ? mid-s.low : s.high-mid)*0.97;
    }
    if (span<=0) return 0;
    double value=(raw-mid)/span;
    return (int16_t)(32767*(value<-1?-1:value>1?1:value));
}

// Keep X and Y on one source. Give deliberate built-in left-stick motion
// priority over a stronger secondary pad. The 5% floor only affects device
// arbitration, so zero dead zone still passes small single-pad movements.
static inline int stick_source(const int16_t axes[][4],int count,int pair,int onboard,
                               int deadzone_pct,int *preferred) {
    int best=-1, strength=-1, local=0;
    *preferred=0;
    for(int k=0;k<count;k++) {
        int x=abs(axes[k][pair]),y=abs(axes[k][pair+1]);
        int level=x>y?x:y;
        if(k==onboard)local=level;
        if(level>strength || (level==strength && k==onboard)) {
            strength=level;
            best=k;
        }
    }
    int threshold=deadzone_pct>5?deadzone_pct:5;
    if(pair==0 && best!=onboard && local*100>=32767*threshold) {
        *preferred=1;
        return onboard;
    }
    return best;
}

// Accept both axes or neither. The two stored hardware ranges must still match.
static inline int stick_load(const char *file,struct stick_axis *axes) {
    FILE *fp=fopen(file,"r");
    if (!fp) return 0;
    struct stick_axis p[2];
    int valid=1;
    for(int i=0;i<2;i++) {
        struct stick_axis *s=&p[i];
        char axis;
        if (fscanf(fp," %c = %8d %8d %8d %8d %8d",&axis,&s->min,&s->max,&s->center,&s->low,&s->high)!=6 || axis!="xy"[i] ||
            !stick_axis_ok(*s) || axes[i].min!=s->min || axes[i].max!=s->max) {
            valid=0;break;
        }
    }
    char extra;
    if (fscanf(fp," %c",&extra)==1 || ferror(fp)) valid=0;
    fclose(fp);
    if (valid) memcpy(axes,p,sizeof p);
    return valid;
}
