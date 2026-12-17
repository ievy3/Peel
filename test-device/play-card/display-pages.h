// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The library and pause menu share these *storage* ids. Moving a row must
// never renumber a profile, the GLES v1 file, icons or performance samples.
enum {
    DISPLAY_COMMON=0, GLES_IMAGE=1, DISPLAY_SYSTEM=2, DISPLAY_INPUT=3,
    GLES_ADVANCED=4, DISPLAY_MANAGE=5, GLES_SPEED=6,
    DISPLAY_TABS=5, DISPLAY_TAB_WIDTH=120,
    DISPLAY_GL_FIRST=24, DISPLAY_MODS=31
};
struct DisplayPage {
    int group,count;
    unsigned char ids[6];
};
static const struct DisplayPage display_pages[]={
    {DISPLAY_COMMON,4,{0,1,4,DISPLAY_MODS}},   // Resolution, fit, FPS, mods
    {GLES_IMAGE,5,{2,5,6,9,26}},              // SGSR, sharpness, sampling, mul, bottom
    {GLES_SPEED,4,{3,7,8,10}},                // Skip, pacing, compilation, cache
    {GLES_ADVANCED,6,{24,25,27,28,29,30}},    // GLES switches, then two overrides
};
static inline const struct DisplayPage *display_page(int group) {
    for(unsigned i=0;i<sizeof display_pages/sizeof display_pages[0];i++)
        if(display_pages[i].group==group) return &display_pages[i];
    return 0;
}
static inline int display_position(int group,int id) {
    const struct DisplayPage *d=display_page(group);
    if(d)for(int i=0;i<d->count;i++) if(d->ids[i]==id) return i;
    return -1;
}
static inline int display_renderer_section(int group) {
    for(int i=0;i<3;i++) if(display_pages[i+1].group==group)return i;
    return -1;
}
static inline int display_renderer_group(int section) {
    return display_pages[1+(section+3)%3].group;
}
static inline const char *display_section_name(int section,int lang) {
    static const char *const names[][4]={
        {"Quality","화질","画质","畫質"},
        {"Performance","성능","性能","效能"},
        {"Advanced","고급","高级","進階"}
    };
    return names[section][lang];
}
static inline int display_tab_hit(double x,double y) {
    return x>=20 && x<620 && y>=12 && y<56 ? (int)((x-20)/DISPLAY_TAB_WIDTH) : -1;
}
