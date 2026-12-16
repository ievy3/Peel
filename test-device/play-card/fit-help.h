// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Same order as peel_screen_fit and FIT_*.
static inline const char *fit_help(int mode,int lang) {
    static const char *const text[][4]={
        {"Full image with bars above and below.","원래 비율을 유지하고 위아래에 여백을 둡니다.","保留完整画面，上下留黑边。","保留完整畫面，上下留黑邊。"},
        {"Stretches the full image vertically.","위아래로 늘려 화면을 채웁니다. 잘리는 부분은 없습니다.","纵向拉伸，显示完整画面。","縱向拉伸，顯示完整畫面。"},
        {"Fills the screen by cropping both sides.","좌우를 잘라 원래 비율로 화면을 채웁니다.","裁掉左右两侧，保持比例并填满屏幕。","裁掉左右兩側，保持比例並填滿螢幕。"},
        {"Crops a little on each side for smaller bars.","좌우를 조금만 잘라 위아래 여백을 줄입니다.","略微裁掉两侧，缩小上下黑边。","略微裁掉兩側，縮小上下黑邊。"},
        {"16:10 · Slight vertical stretch, no crop.","16:10 · 자르지 않고 세로로 살짝 늘립니다.","16:10 · 纵向稍微拉伸，不裁切。","16:10 · 縱向稍微拉伸，不裁切。"}
    };
    return text[(unsigned)mode<sizeof text/sizeof *text?mode:0][(unsigned)lang<4?lang:0];
}
