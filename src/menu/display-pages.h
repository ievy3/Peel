// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "renderer-ui.h"

// Groups are transient navigation IDs. Reordering rows must never change
// stored profiles, the v1 graphics file, icons or performance samples.
enum {
    DISPLAY_COMMON=0, DISPLAY_RENDERER=1, DISPLAY_SYSTEM=2, DISPLAY_INPUT=3,
    DISPLAY_MANAGE=5, DISPLAY_DETAIL=6,
    DISPLAY_TABS=5, DISPLAY_TAB_WIDTH=120,
    DISPLAY_GRAPHICS_FIRST=24, DISPLAY_MODS=31
};
// Library slots 0..3 are also the in-game slots 1..4, after Pause.
enum { TAB_GENERAL, TAB_GRAPHICS, TAB_CONTROLS, TAB_SYSTEM, TAB_MANAGE };
static inline const char *display_tab_title(int tab,int lang) {
    static const char *const titles[DISPLAY_TABS][4]={
        {"General","공통","通用","一般"},
        {"Graphics","그래픽","图形","圖形"},
        {"Controls","입력","输入","輸入"},
        {"System","시스템","系统","系統"},
        {"Manage","관리","管理","管理"}
    };
    return titles[tab][lang];
}
static inline int display_advanced_count(void) {
    return display_renderer()->page_count-1;
}
static inline int display_renderer_section(int group) {
    if(group==DISPLAY_RENDERER)return 0;
    if(group<DISPLAY_DETAIL || group>=DISPLAY_DETAIL+display_advanced_count())return -1;
    return 1+group-DISPLAY_DETAIL;
}
static inline int display_advanced_step(int section,int delta) {
    int n=display_advanced_count();
    return n>0 && section>=1 && section<=n ? 1+(section-1+delta+n)%n : 0;
}
static inline int display_has_pager(int section) {
    return section>0 && display_advanced_count()>1;
}
static inline const struct DisplayPage *display_page(int group) {
    static const struct DisplayPage common={4,{0,1,4,DISPLAY_MODS}};
    if(group==DISPLAY_COMMON)return &common;
    int section=display_renderer_section(group);
    return section<0 ? 0 : &display_renderer()->pages[section];
}
static inline int display_group_for_row(int id) {
    const struct RendererUI *renderer=display_renderer();
    for(int i=0;i<renderer->page_count;i++) {
        const struct DisplayPage *page=&renderer->pages[i];
        for(int j=0;j<page->count;j++)
            if(page->ids[j]==id)return i ? DISPLAY_DETAIL+i-1 : DISPLAY_RENDERER;
    }
    return DISPLAY_COMMON;
}
static inline int display_position(int group,int id) {
    const struct DisplayPage *d=display_page(group);
    if(d)for(int i=0;i<d->count;i++) if(d->ids[i]==id) return i;
    return -1;
}
// Actions have no persistent option number.
enum { DISPLAY_NONE, DISPLAY_SCALE, DISPLAY_ADVICE, DISPLAY_MORE };
static inline int display_action_count(int group) {
    return group==DISPLAY_COMMON?2:group==DISPLAY_RENDERER && display_advanced_count()>0;
}
static inline int display_action(int group,int line) {
    const struct DisplayPage *page=display_page(group);
    if(!page || line<page->count || line>=page->count+display_action_count(group))return DISPLAY_NONE;
    return group==DISPLAY_RENDERER?DISPLAY_MORE:line==page->count?DISPLAY_SCALE:DISPLAY_ADVICE;
}
static inline const char *display_action_name(int action,int lang) {
    static const char *const names[][4]={
        {"","","",""},
        {"Auto scale","자동 배율","动态分辨率","動態解析度"},
        {"Performance advice","실측 기반 추천","性能建议","效能建議"},
        {"Advanced","고급 설정","高级设置","進階設定"}
    };
    return names[action][lang];
}
static inline const char *display_action_help(int action,int lang) {
    if(action==DISPLAY_MORE)return display_renderer()->advanced_help[lang];
    static const char *const hints[][4]={
        {"","","",""},
        {"Bottom resolution can further limit the bottom screen.",
            "내부 해상도가 상한이며 하단은 더 낮게 설정할 수 있습니다.",
            "内部分辨率是双屏上限。下屏分辨率可单独设得更低。","內部解析度是雙螢幕上限。下螢幕解析度可單獨設得更低。"},
        {"Review this game's last session and suggested changes.","이 게임의 지난 측정 결과와 추천 설정을 확인합니다.","查看本游戏上次的测量结果和设置建议。","查看本遊戲上次的測量結果與設定建議。"},
    };
    return hints[action][lang];
}
static inline int display_tab_hit(double x,double y) {
    return x>=20 && x<620 && y>=12 && y<56 ? (int)((x-20)/DISPLAY_TAB_WIDTH) : -1;
}
