// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#include "display-pages.h"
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
enum { CARD_MENU_VOLUME=100, QUICK_SCALE=5, QUICK_COUNT=6, CONTROL_FF_LIMIT=20, CONTROL_FF_AUDIO=21, CONTROL_TILT=22, CARD_API=31 };
// L/R and touch use these page IDs directly as positions in the pause bar.
enum { PAGE_PAUSE=0, PAGE_QUICK=1+TAB_GENERAL, PAGE_VIDEO=1+TAB_GRAPHICS,
       PAGE_INPUT=1+TAB_CONTROLS, PAGE_SYSTEM=1+TAB_SYSTEM, PAGE_GRAPHICS, PAGE_DETAIL };
// The two contiguous groups keep their legacy key offsets.
static inline int card_first(int page) {
    return page==PAGE_SYSTEM?12:page==PAGE_INPUT?17:-1;
}
// Key 5 is Auto scale. System leaves out interface language and theme.
static inline int card_option_index(int key) {
    if(presentation_row(key))return key;
    return key<QUICK_SCALE ? key : key==QUICK_SCALE ? -1 :
           key<card_first(PAGE_SYSTEM) ? key-1 : key+1;
}
// PAGE_GRAPHICS is the fallback when there is no game profile. Normal
// menus group rows by purpose and translate them to the original card keys.
static inline int card_group(int page) {
    if(page==PAGE_QUICK)return DISPLAY_COMMON;
    if(page==PAGE_VIDEO)return DISPLAY_RENDERER;
    if(page>=PAGE_DETAIL && page<PAGE_DETAIL+display_advanced_count())
        return DISPLAY_DETAIL+(page-PAGE_DETAIL);
    return -1;
}
static inline int card_section(int page) {return display_renderer_section(card_group(page));}
static inline int card_fallback(void) {
    return display_renderer()->legacy_graphics_menu ? PAGE_GRAPHICS : PAGE_PAUSE;
}
static inline int card_advanced_entry(void) {
    return display_advanced_count() ? PAGE_DETAIL : PAGE_VIDEO;
}
static inline int card_next_advanced(int page,int delta) {
    int section=display_advanced_step(card_section(page),delta);
    return section ? PAGE_DETAIL+section-1 : PAGE_VIDEO;
}
static inline int card_action(int page,int row) {
    return display_action(card_group(page),row);
}
static inline int card_tab_id(int page) {
    return card_section(page)>=0 || page==PAGE_GRAPHICS?PAGE_VIDEO:page;
}
static inline int card_count(int page) {
    const struct DisplayPage *d=display_page(card_group(page));
    if(d)return d->count+display_action_count(card_group(page));
    if(page==PAGE_INPUT)return CONTROL_TILT-card_first(page)+2; // mapping
    if(page==PAGE_SYSTEM)return card_first(PAGE_INPUT)-card_first(page)+1; // menu volume
    return 0;
}
static inline int card_mapping_row(int page,int row) {
    return page==PAGE_INPUT && row==card_count(PAGE_INPUT)-1;
}
static inline int card_gfx_row(int page,int row) {
    const struct DisplayPage *d=display_page(card_group(page));
    if(!d || row<0 || row>=d->count || d->ids[row]<DISPLAY_GRAPHICS_FIRST || d->ids[row]>DISPLAY_MODS)return -1;
    return d->ids[row]-DISPLAY_GRAPHICS_FIRST;
}
static inline int card_key(int page,int row) {
    if(row<0 || row>=card_count(page) || card_mapping_row(page,row))return -1;
    const struct DisplayPage *d=display_page(card_group(page));
    if(d) {
        if(row>=d->count)return card_action(page,row)==DISPLAY_SCALE?QUICK_SCALE:-1;
        int id=d->ids[row];
        if(id==DISPLAY_API)return CARD_API;
        if(presentation_row(id))return id;
        return id>=DISPLAY_GRAPHICS_FIRST?-1:id<QUICK_SCALE?id:id+1;
    }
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
struct card_report {const char *summary,*setting,*before,*after;};
struct card_report card_advice(int lang);
int card_scale_ready(void);
int card_half_override(const char* profile);
int card_half_default(void);
int card_graphics_change(int row,int step);
// Source: 0 explicit, 1 global, 2 title default.
int card_gpu_mode(int *inherited);
struct card_text card_graphics_text(int i,int lang);
int card_get(int i,int lang,struct card_row* row);
// Setting IDs, not card keys. The launch values are those of the first card_open for a profile.
enum { CHANGED_ALL=-1, CHANGED_SCALE=-2 };
int card_changed(int id);
int card_blocked(int id);
int card_asks_vulkan(int step);
int card_change(int i,int step,int live);
const char* card_live_value(int i,int idx,int lang);
int card_commit(const char* profile,unsigned long long seconds);
#ifdef __cplusplus
}
#endif
