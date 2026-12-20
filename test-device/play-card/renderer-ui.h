// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Shared presentation settings follow the legacy graphics and mod rows.
enum { FILTER_MODE=32, FILTER_STRENGTH, FILTER_SCREEN, FILTER_COLOR, FILTER_END };
static inline int filter_row(int id) { return id>=FILTER_MODE && id<FILTER_END; }

// Shared C/C++ UI contract. Page zero is the renderer tab, followed by
// optional advanced pages. Rows are stable setting IDs, not menu indices.
// Reserve one of the six rows on page zero for Advanced when needed.
struct DisplayPage {
    int count;
    unsigned char ids[6];
};
struct RendererUI {
    const char *name;
    const struct DisplayPage *pages;
    int page_count;
    int legacy_graphics_menu; // Fallback with no game profile uses GLES storage.
    const char *advanced_help[4];
};

// Keep the backend choice in one place. A future selector must use the
// effective renderer supported by the running core, never a raw preference.
static inline const struct RendererUI *display_renderer(void) {
    static const struct DisplayPage gles_pages[]={
        {5,{2,FILTER_MODE,FILTER_STRENGTH,FILTER_SCREEN,FILTER_COLOR}},
        {4,{5,6,9,26}},             // Sharpness, sampling, mul, bottom
        {4,{3,7,8,10}},             // Skip, pacing, compilation, cache
        {6,{24,25,27,28,29,30}},    // GLES switches and two overrides
    };
    static const struct RendererUI gles={
        "OpenGL ES",gles_pages,sizeof gles_pages/sizeof gles_pages[0],1,
        {"Adjust frame pacing, shader cache and GPU options.","프레임 처리, 셰이더 캐시와 GPU 옵션을 조정합니다.","调整帧节奏、着色器缓存和 GPU 选项。","調整幀節奏、著色器快取與 GPU 選項。"}
    };
    return &gles;
}
