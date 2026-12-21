// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "button-map.h"

// Both menus use 640 x 480 logical touch coordinates. Keep the original
// step until approval: a reset must restore inheritance, not pin Vulkan.
struct vulkan_prompt { int open,step; };
enum { VK_BUTTON_X=70, VK_BUTTON_Y=333, VK_BUTTON_W=243, VK_BUTTON_H=52 };
static inline int vulkan_answer(unsigned buttons,int x,int y) {
    if(buttons&1) return -1; // B takes priority over A
    if(buttons&256) return 1;
    if(y<VK_BUTTON_Y || y>=VK_BUTTON_Y+VK_BUTTON_H) return 0;
    if(x>=VK_BUTTON_X && x<VK_BUTTON_X+VK_BUTTON_W) return -1;
    if(x>=640-VK_BUTTON_X-VK_BUTTON_W && x<640-VK_BUTTON_X) return 1;
    return 0;
}

enum vulkan_scope { VULKAN_GLOBAL, VULKAN_GAME, VULKAN_NO_GAME };
static inline void vulkan_draw(struct map_painter p,int lang,enum vulkan_scope scope,uint32_t *lower,int height) {
    static const char *const lines[][4]={
        {"Vulkan is experimental","Vulkan 실험 기능","Vulkan 实验功能","Vulkan 實驗功能"},
        {"Some games may run slower with Vulkan.","게임에 따라 성능이 떨어질 수 있습니다.","部分游戏使用 Vulkan 时可能变慢。","部分遊戲使用 Vulkan 時可能變慢。"},
        {"Graphics may glitch or a game may fail to start.","화면이 깨지거나 게임이 실행되지 않을 수 있습니다.","画面可能异常，游戏也可能无法启动。","畫面可能異常，遊戲也可能無法啟動。"},
        {"If this happens, switch back to OpenGL.","문제가 생기면 OpenGL로 돌아가세요.","如遇问题，请切换回 OpenGL。","如遇問題，請切換回 OpenGL。"},
        {"To try one game first, cancel with B, then press Y.","한 게임만 먼저 시험하려면 B로 취소한 뒤 Y를 누르세요.","建议先按 B 取消，再按 Y 为单个游戏试用。","建議先按 B 取消，再按 Y 為單一遊戲試用。"},
        {"Applies to this game on its next launch.","다음 실행부터 이 게임에 적용됩니다.","下次启动此游戏时生效。","下次啟動此遊戲時生效。"},
        {"Vulkan will be the default for games.","Vulkan이 게임의 기본 설정이 됩니다.","Vulkan 将成为游戏的默认选项。","Vulkan 將成為遊戲的預設選項。"},
        {"Cancel","취소","取消","取消"},
        {"Use Vulkan","사용","使用 Vulkan","使用 Vulkan"}
    };
    const uint32_t panel=0x222328,ink=0x121215,text=0xf9f5ec,accent=0xffa334;
    for(int i=0;i<p.panel_width*height;i++) lower[i]=(lower[i]>>1)&0x7f7f7f;
    p.box(p.ctx,1,42,63,556,350,24,panel);
    p.text(p.ctx,1,64,110,26,512,accent,lines[0][lang],1);
    for(int i=1;i<=3;i++)
        p.text(p.ctx,1,62,132+34*i,18,516,text,lines[i][lang],1);
    p.text(p.ctx,1,62,284,18,516,0x79dfc2,lines[4+scope][lang],1);
    for(int i=0;i<2;i++) {
        int x=i?640-VK_BUTTON_X-VK_BUTTON_W:VK_BUTTON_X;
        p.box(p.ctx,1,x,VK_BUTTON_Y,VK_BUTTON_W,VK_BUTTON_H,14,i?accent:0x393a44);
        p.box(p.ctx,1,x+14,VK_BUTTON_Y+11,30,30,15,i?ink:text);
        p.text(p.ctx,1,x+14,VK_BUTTON_Y+26,17,30,i?accent:ink,i?"A":"B",1);
        p.text(p.ctx,1,x+46,VK_BUTTON_Y+26,19,VK_BUTTON_W-54,i?ink:text,lines[7+i][lang],1);
    }
}
