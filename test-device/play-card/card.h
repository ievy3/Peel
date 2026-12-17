// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include <stdio.h>

// Each game has its own history next to its path-based settings. No save data here.
struct card_record {
    unsigned long long seconds, last, sessions;
};
static inline int card_read(const char* path, struct card_record* out) {
    FILE* f=fopen(path,"r");
    if (!f) return 0;
    struct card_record r;
    int ok=fscanf(f,"play1 %12llu %10llu %10llu",&r.seconds,&r.last,&r.sessions)==3 &&
           r.last<=r.seconds && r.sessions>0;
    fclose(f);
    if (ok) *out=r;
    return ok;
}
static inline void card_time(char* dst,size_t capacity,unsigned long long secs) {
    snprintf(dst,capacity,"%llu:%02llu:%02llu",secs/3600,secs/60%60,secs%60);
}
struct play_clock {
    double start, elapsed;
    int running;
};
static inline void card_start(struct play_clock* c,double now) {
    if (!c->running) { c->start=now; c->running=1; }
}
static inline void card_pause(struct play_clock* c,double now) {
    if (c->running && now>c->start) c->elapsed+=now-c->start;
    c->running=0;
}
enum { CARD_MENU_VOLUME=100, QUICK_SCALE=5, QUICK_COUNT=6, CONTROL_FF_LIMIT=20, CONTROL_FF_AUDIO=21, CONTROL_TILT=22 };
enum { PAGE_PAUSE, PAGE_QUICK, PAGE_VIDEO, PAGE_SYSTEM, PAGE_INPUT, PAGE_GRAPHICS, PAGE_COUNT };
// The running game has Auto scale on Quick and omits app-wide Interface language.
static inline int card_first(int page) {
    static const int first[]={0,0,6,12,17,CONTROL_TILT+1};
    return first[page];
}
// Quick has one extra row. System leaves out interface language and theme.
static inline int card_option_index(int key) {
    return key<QUICK_SCALE ? key : key==QUICK_SCALE ? -1 :
           key<card_first(PAGE_SYSTEM) ? key-1 : key+1;
}
static inline int card_count(int page) { return card_first(page+1)-card_first(page)+(page==PAGE_INPUT || page==PAGE_SYSTEM); }
static inline int card_mapping_row(int page,int row) {
    return page==PAGE_INPUT && row==card_count(PAGE_INPUT)-1;
}
static inline int card_key(int page,int row) {
    return page==PAGE_SYSTEM && row==5?CARD_MENU_VOLUME:card_first(page)+row;
}
struct card_text {
    const char* label;
    const char* help;
};
struct card_row {
    const char* label;
    const char* help;
    const char* value;
    int index, custom;
};
#ifdef __cplusplus
extern "C" {
#endif
enum { CARD_MOVE=1, CARD_SELECT, CARD_BACK, CARD_SAVED, CARD_ERROR };
struct _snd_pcm;
int card_animations_enabled(void);
int card_sounds_enabled(void);
void card_cue(struct _snd_pcm* handle,int cue);
int card_open(const char* profile);
void card_close(void);
int card_scale_ready(void);
int card_half_override(const char* profile);
int card_graphics_change(int row,int step);
int card_gpu_mode(int *inherited);
struct card_text card_graphics_text(int i,int lang);
int card_get(int i,int lang,struct card_row* row);
int card_change(int i,int step,int live);
const char* card_live_value(int i,int idx,int lang);
int card_commit(const char* profile,unsigned long long seconds);
#ifdef __cplusplus
}
#endif
