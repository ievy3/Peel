// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdlib.h>
#include <string.h>

// Shared presentation settings follow the legacy graphics and mod rows.
enum { DISPLAY_API=32, FILTER_MODE, FILTER_STRENGTH, FILTER_SCREEN, FILTER_COLOR, FILTER_END, DISPLAY_VERT=FILTER_END, DISPLAY_LOOKAHEAD, DISPLAY_SCALING, DISPLAY_LATENCY, DISPLAY_VK_DRIVER, DISPLAY_SLIDER, DISPLAY_TIMING,
#ifdef PEEL_IDLE_HEADER
    DISPLAY_IDLE,
#endif
    DISPLAY_END };
// Duo Lite has one Vulkan driver and dims its bottom panel. Android has its own page for drivers, outside these settings.
#ifdef PEEL_IDLE_HEADER
#define DISPLAY_OUTPUT_PAGE {5,{DISPLAY_SCALING,DISPLAY_LATENCY,DISPLAY_SLIDER,DISPLAY_TIMING,DISPLAY_IDLE}}
#elif PEEL_SYSTEM_GPU
#define DISPLAY_OUTPUT_PAGE {4,{DISPLAY_SCALING,DISPLAY_LATENCY,DISPLAY_SLIDER,DISPLAY_TIMING}}
#else
#define DISPLAY_OUTPUT_PAGE {5,{DISPLAY_SCALING,DISPLAY_LATENCY,DISPLAY_VK_DRIVER,DISPLAY_SLIDER,DISPLAY_TIMING}}
#endif
static inline int filter_row(int id) { return id>=FILTER_MODE && id<FILTER_END; }

static inline int presentation_row(int id) { return filter_row(id) || id==DISPLAY_VERT || id==DISPLAY_LOOKAHEAD || id==DISPLAY_SCALING || (id>=DISPLAY_LATENCY && id<DISPLAY_END); }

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

// Keep the backend choice in one place. PEEL_VK_DIRECT is the renderer the
// launcher really started, never the raw preference. The library has neither
// and shows the OpenGL pages, which hold every setting.
static inline const struct RendererUI *renderer_ui(int use_vulkan) {
    static const struct DisplayPage gles_pages[]={
        {5,{DISPLAY_API,FILTER_MODE,FILTER_STRENGTH,FILTER_SCREEN,FILTER_COLOR}},
        {6,{2,5,6,9,26,DISPLAY_VERT}}, // Top and bottom display options
        {5,{3,7,8,DISPLAY_LOOKAHEAD,10}}, // Skip, pacing, compilation, lookahead, cache
        {6,{24,25,27,28,29,30}},    // GLES switches and two overrides
        DISPLAY_OUTPUT_PAGE,
    };
    static const struct RendererUI gles={
        "OpenGL ES",gles_pages,sizeof gles_pages/sizeof gles_pages[0],1,
        {"Adjust frame pacing, shader cache and GPU options.","프레임 처리, 셰이더 캐시와 GPU 옵션을 조정합니다.","调整帧节奏、着色器缓存和 GPU 选项。","調整幀節奏、著色器快取與 GPU 選項。"}
    };
    static const struct DisplayPage vulkan_pages[]={
        {5,{DISPLAY_API,FILTER_MODE,FILTER_STRENGTH,FILTER_SCREEN,FILTER_COLOR}},
        {6,{2,5,6,9,26,DISPLAY_VERT}},
        {4,{3,7,8,29}},             // Skip, pacing, compilation, half-scale targets
        DISPLAY_OUTPUT_PAGE,
    };
    static const struct RendererUI vulkan={
        "Vulkan",vulkan_pages,sizeof vulkan_pages/sizeof vulkan_pages[0],1,
        {"Adjust frame pacing and GPU options.","프레임 처리와 GPU 옵션을 조정합니다.","调整帧节奏和 GPU 选项。","調整幀節奏與 GPU 選項。"}
    };
    return use_vulkan ? &vulkan : &gles;
}
static inline const struct RendererUI *display_renderer(void) {
    const char *used=getenv("PEEL_VK_DIRECT");
    return renderer_ui(used && !strcmp(used,"1"));
}
static inline int renderer_has_row(int use_vulkan,int id) {
    const struct RendererUI *ui=renderer_ui(use_vulkan);
    for(int i=0;i<ui->page_count;i++)
        for(int j=0;j<ui->pages[i].count;j++)
            if(ui->pages[i].ids[j]==id)return 1;
    return 0;
}
// The Vulkan pages leave out the shader cache limit too, but MaliSX2 still uses that cache.
static inline int opengl_only_row(int id) {
    return id!=10 && renderer_has_row(0,id) && !renderer_has_row(1,id);
}
