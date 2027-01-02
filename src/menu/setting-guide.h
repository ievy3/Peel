// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "marks.h"
// Why a setting has no effect with the other choices made. It can still be changed.
enum setting_block { BLOCK_NONE, BLOCK_OPENGL, BLOCK_VULKAN, BLOCK_SGSR, BLOCK_FILTER, BLOCK_COLOR, BLOCK_SKIP, BLOCK_VERT };
static inline const char *setting_block_text(int why,int lang) {
    static const char *const text[][4]={
        {"","","",""},
        {"OpenGL only","OpenGL 전용","仅限 OpenGL","僅限 OpenGL"},
        {"Vulkan only","Vulkan 전용","仅限 Vulkan","僅限 Vulkan"},
        {"Used with SGSR on","SGSR를 켜면 사용","开启 SGSR 后可用","開啟 SGSR 後可用"},
        {"Used with a filter on","필터를 켜면 사용","开启滤镜后可用","開啟濾鏡後可用"},
        {"Used with a filter or color on","필터나 색감 보정을 켜면 사용","开启滤镜或校色后可用","開啟濾鏡或校色後可用"},
        {"Used with Skip draws","셰이더 일부 생략에서 사용","选择跳过绘制后可用","選擇略過繪製後可用"},
        {"Vert+ is on","시야 확장 사용 중","视野扩展已开启","視野擴展已開啟"},
    };
    return text[why][lang>=0 && lang<4?lang:0];
}
// Stable starting points only. Per-game measurements stay in Performance Advice.
static inline const char *setting_guide(int mark,int lang) {
    static const struct { int mark; const char *text[4]; } tips[]={
        {MARK_RESOLUTION,{"GPU · Start at 1×","GPU 부하 · 1배부터","GPU 负载 · 从 1× 开始","GPU 負載 · 從 1× 開始"}},
        {MARK_UPSCALE,{"GPU · Try SGSR at 1×","GPU 부하 · 1배에서 SGSR","GPU 负载 · 1× 搭配 SGSR","GPU 負載 · 1× 搭配 SGSR"}},
        {MARK_SKIP,{"Slow game · Try On","속도가 느리면 켬","速度慢时建议开启","速度慢時建議開啟"}},
        {MARK_PACE,{"Pacing · Use Auto","프레임 간격 · 자동 권장","帧间隔 · 建议自动","畫格間隔 · 建議自動"}},
        {MARK_COMPILE,{"Missing objects · Wait","물체가 안 보이면 대기","物体缺失时选等待","物件缺失時選等待"}},
        {MARK_MULTIPLY,{"Visual errors · Try On","화면이 깨지면 켬","画面异常时试试开启","畫面異常時試試開啟"}},
        {MARK_CACHE,{"SD space · Up to 2 GB","SD 공간 · 최대 2 GB","SD 空间 · 最多 2 GB","SD 空間 · 最多 2 GB"}},
        {MARK_CPU,{"Timing · Start at 100%","동작 속도 · 100% 권장","时序 · 建议 100%","時序 · 建議 100%"}},
        {MARK_DEDUP,{"Compile less · On","컴파일 절감 · 켬 권장","减少编译 · 建议开启","減少編譯 · 建議開啟"}},
        {MARK_DEPTH,{"Overlap errors · Off","겹침 오류가 있으면 끔","遮挡异常时关闭","遮擋異常時關閉"}},
        {MARK_BOTTOM,{"GPU · Try 0.75× if slow","느리면 하단 0.75배","速度慢时下屏试用 0.75×","速度慢時下螢幕試用 0.75×"}},
        {MARK_REUSE,{"Static screens · On","정적인 하단 화면은 켬","静态下屏建议开启","靜態下螢幕建議開啟"}},
        {MARK_LOG,{"Testing only · Off","평소에는 끔 권장","日常使用建议关闭","日常使用建議關閉"}},
        {MARK_HALF,{"Blurry text · Off","글자가 흐리면 끔","文字模糊时关闭","文字模糊時關閉"}},
        {MARK_GEOMETRY,{"GPU · Start with On","GPU 처리 · 켬 권장","GPU 处理 · 建议开启","GPU 處理 · 建議開啟"}},
    };
    for(unsigned i=0;i<sizeof tips/sizeof tips[0];++i)
        if(tips[i].mark==mark)return tips[i].text[lang>=0 && lang<4?lang:0];
    return 0;
}
