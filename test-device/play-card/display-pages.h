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
// Actions have no persistent option number. The two advanced screens are
// consecutive pages of one list, with up/down crossing the page boundary.
enum { DISPLAY_NONE, DISPLAY_SCALE, DISPLAY_ADVICE, DISPLAY_MORE };
static inline int display_action_count(int group) {
    return group==DISPLAY_COMMON?2:group==GLES_IMAGE?1:0;
}
static inline int display_action(int group,int line) {
    const struct DisplayPage *page=display_page(group);
    if(!page || line<page->count || line>=page->count+display_action_count(group))return DISPLAY_NONE;
    return group==GLES_IMAGE?DISPLAY_MORE:line==page->count?DISPLAY_SCALE:DISPLAY_ADVICE;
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
    static const char *const hints[][4]={
        {"","","",""},
        {"At 1×, lower the bottom screen first when needed.","1배에서 부하가 높아지면 하단 해상도부터 낮춥니다.","1× 时负载较高会先降低下屏分辨率。","1× 時負載較高會先降低下螢幕解析度。"},
        {"Review this game's last session and suggested changes.","이 게임의 지난 측정 결과와 추천 설정을 확인합니다.","查看本游戏上次的测量结果和设置建议。","查看本遊戲上次的測量結果與設定建議。"},
        {"Adjust frame pacing, shader cache and GPU options.","프레임 처리, 셰이더 캐시와 GPU 옵션을 조정합니다.","调整帧节奏、着色器缓存和 GPU 选项。","調整幀節奏、著色器快取與 GPU 選項。"}
    };
    return hints[action][lang];
}
static inline int display_tab_hit(double x,double y) {
    return x>=20 && x<620 && y>=12 && y<56 ? (int)((x-20)/DISPLAY_TAB_WIDTH) : -1;
}
