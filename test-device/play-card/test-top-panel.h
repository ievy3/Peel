// SPDX-License-Identifier: GPL-3.0-or-later
// Capture the exact properties submitted by the native menu and game.
static uint64_t plane_props[11];
int drmModeAtomicAddProperty(drmModeAtomicReq *req,uint32_t object,uint32_t id,uint64_t value) {
    assert(id>0 && id<11);
    plane_props[id]=value;
    return id;
}
static void test_panel(void) {
    assert(use_fixed_top(640,480,NULL) && !use_fixed_top(1024,768,NULL));
    assert(!use_fixed_top(640,480,"0") && use_fixed_top(1024,768,"1"));
    scr[0]=(struct screen){.crtc=21,.p_crtc=1,.p_sx=2,.p_sy=3,.p_sw=4,.p_sh=5,
        .p_cx=6,.p_cy=7,.p_cw=8,.p_ch=9,.p_rot=10,.rot_0=1,.rot_reflect_y=32};
    PW=640;PH=480;fixed_top=modeset_done=1;
    native_panel(NULL,0);
    const uint64_t expected[]={0,21,0,0,640u<<16,480u<<16,0,0,640,480,1};
    assert(!memcmp(plane_props,expected,sizeof expected));
    scr[1]=scr[0];
    native_panel(NULL,1);
    assert(plane_props[3]==(uint64_t)PH<<16);
    native_panel_at(NULL,1,0);
    assert(!memcmp(plane_props,expected,sizeof expected));
    scr[1]=(struct screen){0};
    for (int b=0;b<NBUF;b++) {
        bufs[b].fb=20+b;top_panel[b].fb=30+b;
        assert(game_fb(b,0)==30+b && game_fb(b,1)==20+b);
        bufs[b].fb=top_panel[b].fb=0;
    }
    for (FW=300;FW<=1600;FW+=100) {
        FH=FW*480/400;hud_capacity=margin_capacity(FW);
        for (fit_mode=0;fit_mode<FIT_N;fit_mode++) {
            for (int hud=0;hud<2;hud++) {
                memset(plane_props,0xff,sizeof plane_props);plane_props[0]=0;
                game_rects(NULL,0,hud?hud_margin():0);
                assert(!memcmp(plane_props,expected,sizeof expected));
            }
        }
    }
    fixed_top=0;fit_mode=FIT_ASPECT;FW=400;FH=480;
    game_rects(NULL,0,0);
    assert(plane_props[9]==384 && plane_props[7]==48 && plane_props[10]==33);
    scr[0]=(struct screen){0};modeset_done=0;
    puts("PASS fixed top plane across all fits, HUD and 0.75x to 4x, direct plane unchanged");
}
