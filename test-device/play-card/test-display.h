// SPDX-License-Identifier: GPL-3.0-or-later
static void test_swap(void) {
    int old_pw=PW,old_ph=PH,old_fw=FW,old_fh=FH,range[4]={t_minx,t_maxx,t_miny,t_maxy};
    memset(scr,0,sizeof scr);
    for(int s=0;s<2;s++) { scr[s].crtc=100+s; scr[s].mode.hdisplay=640; scr[s].mode.vdisplay=480; }
    PW=640;PH=480;FW=400;FH=480;
    t_minx=t_miny=0;t_maxx=639;t_maxy=479; t_down=1; t_x=320; t_y=240; menu_touch_block=0;
    double x,y;
    assert(game_touch() && touch_frame(&x,&y) && x>199 && x<201 && y>359 && y<361);
    screens_set(1);
    assert(screens_swapped && scr[0].crtc==101 && scr[1].crtc==100);
    // One touchscreen: the lower panel is a touchpad for the same spot.
    assert(game_touch() && touch_frame(&x,&y) && x>199 && x<201 && y>359 && y<361);
    // Two touchscreens: only the upper one reaches the game.
    top_touch.fd=99;
    assert(!game_touch());
    const struct input_event press[]={{.type=EV_ABS,.code=ABS_MT_SLOT,.value=0},
        {.type=EV_ABS,.code=ABS_MT_POSITION_X,.value=639},{.type=EV_ABS,.code=ABS_MT_POSITION_Y,.value=0},
        {.type=EV_ABS,.code=ABS_MT_TRACKING_ID,.value=5}};
    for(int i=0;i<4;i++) top_touch_event(&press[i]);
    assert(game_touch() && touch_frame(&x,&y) && x>358 && x<=359 && y<241);
    touch_hold(); assert(!game_touch());                       // held across a menu
    top_touch_event(&(struct input_event){.type=EV_ABS,.code=ABS_MT_TRACKING_ID,.value=-1});
    top_touch_event(&press[3]); assert(game_touch());
    // The menu keeps its panels, the game copies follow the swap.
    for(int s=0;s<2;s++) { scr[s].p_crtc=1; scr[s].p_sx=2; scr[s].p_sy=3; scr[s].p_sw=4; scr[s].p_sh=5;
        scr[s].p_cx=6; scr[s].p_cy=7; scr[s].p_cw=8; scr[s].p_ch=9; scr[s].p_rot=10; scr[s].rot_0=1; }
    native_panel(NULL,0); assert(plane_props[1]==100 && !plane_props[3]);
    native_panel(NULL,1); assert(plane_props[1]==101 && plane_props[3]==480u<<16);
    fixed_low=1; game_rects(NULL,1,0); assert(plane_props[1]==100 && plane_props[9]==480 && !plane_props[3]);
    bufs[0].fb=1; low_panel[0].fb=2; top_panel[0].fb=3;
    assert(game_fb(0,1)==2 && game_fb(0,0)==1);
    bufs[0].fb=low_panel[0].fb=top_panel[0].fb=0; fixed_low=0;
    screens_set(0);
    assert(!screens_swapped && scr[0].crtc==100);
    scr[1].mode.hdisplay=1024; screens_set(1); assert(!screens_swapped);
    memset(scr,0,sizeof scr); memset(&top_touch,0,sizeof top_touch); top_touch.fd=-1;
    t_down=t_x=t_y=menu_touch_block=0;
    t_minx=range[0];t_maxx=range[1];t_miny=range[2];t_maxy=range[3];
    PW=old_pw;PH=old_ph;FW=old_fw;FH=old_fh;
    puts("PASS swapped screens, upper touchscreen, touchpad fallback and menus that stay in place");
}
static void test_border_planes(void) {
    struct border_band bands[2];
    struct border_plane a={.id=42,.prop={1,2,3,4,5,6,7,8,9,10}};
    int w=PW,h=PH;
    uint32_t crtc=scr[0].crtc;
    PW=1024; PH=768; scr[0].crtc=72; border_fb=93;
    assert(!border_bands(bands,0,768));
    assert(border_bands(bands,0,614)==1 && bands[0].y==614 && bands[0].h==154);
    assert(border_bands(bands,154,614)==1 && !bands[0].y && bands[0].h==154);
    assert(border_bands(bands,77,614)==2);
    for(int i=0;i<2;i++) {
        int y=i?691:0;
        assert(border_set(NULL,a,bands[i]));
        uint64_t expected[]={0,93,72,0,(uint64_t)y<<16,1024u<<16,77u<<16,0,y,1024,77};
        assert(!memcmp(plane_props,expected,sizeof expected));
    }
    border_live[0]=a;
    assert(border_detach(NULL,42,0) && plane_props[1]==93 && plane_props[2]==72);
    assert(border_detach(NULL,0,0) && !plane_props[1] && !plane_props[2]);
    border_live[0]=(struct border_plane){0};
    PW=w; PH=h; scr[0].crtc=crtc; border_fb=0;
    puts("PASS Vulkan border source rows, one or two bands, no overlap and detach");
}
static void test_display(void) {
    test_border_planes();
    struct tool_view t={.page=1};
    assert(light_change(0,0)==60 && light_change(1,0)==30);
    tools_event(&t,128,-1,-1);
    assert(light_get(0,"brightness")==1166 && light_get(1,"brightness")==300);
    tools_event(&t,0,470,148);
    assert(t.row==1 && light_get(1,"brightness")==200 && light_get(0,"brightness")==1166);
    for(int i=0;i<15;i++) light_change(0,1);
    assert(light_change(0,0)==100);
    for(int i=0;i<15;i++) light_change(1,-1);
    assert(light_change(1,0)==10);
    t.row=2;
    tools_event(&t,256,-1,-1);
    assert(top_edge==EDGE_TOP && !top_art && !t.error);
    int x,y,w,h;
    for(PW=640;PW<=1024;PW+=384) {
        PH=PW*3/4;
        for(fit_mode=0;fit_mode<FIT_N;fit_mode++) {
            panel_rect(0,&x,&y,&w,&h);
            assert(!y && h<=PH && w==PW && !hud_margin());
            panel_rect(1,&x,&y,&w,&h);
            assert(!y && h==PH && w==PW);
        }
    }
    // Bottom: the image ends at the panel edge, the counter keeps its centered size.
    tools_event(&t,256,-1,-1);
    assert(top_edge==EDGE_BOTTOM);
    for(PW=640;PW<=1024;PW+=384) {
        PH=PW*3/4; hud_capacity=margin_capacity(FW);
        for(fit_mode=0;fit_mode<FIT_N;fit_mode++) {
            panel_rect(0,&x,&y,&w,&h);
            assert(y+h==PH && !(y&1) && w==PW);
            int rows=hud_margin();
            top_edge=EDGE_CENTER; assert(hud_margin()==rows); top_edge=EDGE_BOTTOM;
            panel_rect(1,&x,&y,&w,&h);
            assert(!y && h==PH && w==PW);
        }
    }
    fit_mode=FIT_ASPECT;
    tools_event(&t,256,-1,-1); assert(top_edge==EDGE_CENTER);
    tools_event(&t,64,-1,-1); assert(top_edge==EDGE_BOTTOM);
    tools_event(&t,64,-1,-1); assert(top_edge==EDGE_TOP);
    tools_event(&t,64,-1,-1);
    assert(!top_edge);
    t.row=3;
    // No picture: PNG is skipped in both directions without an error.
    for(int i=BORDER_GRAY;i<BORDER_N;i++) { tools_event(&t,256,-1,-1); assert(top_art==i && border_on() && !t.error); }
    tools_event(&t,256,-1,-1); assert(!top_art && !border_on());
    tools_event(&t,64,-1,-1); assert(top_art==BORDER_ORANGE && !t.error);
    PW=640;PH=480;
    uint32_t *bars=calloc(PW*PH,4); assert(bars);
    panel_rect(0,&x,&y,&w,&h); border_preview(bars,y,h);
    assert(bars[0]==0xe9812c && bars[y*PW-1]==0xe9812c && !bars[y*PW] && !bars[(y+h)*PW-1] &&
           bars[(y+h)*PW]==0xe9812c && bars[PW*PH-1]==0xe9812c);
    free(bars);
    tools_event(&t,256,-1,-1); assert(!top_art);
    FILE *bad=fopen(PANEL_PNG,"wb"); assert(bad && fputs("broken",bad)>=0 && !fclose(bad));
    tools_event(&t,256,-1,-1); assert(top_art==BORDER_GRAY && t.error==3);
    tools_event(&t,64,-1,-1); assert(!top_art && t.error==3);
    int old_w=PW,old_h=PH;
    PW=2; PH=2;
    uint32_t padded[]={0,0,42,0,0,43};
    top_art=BORDER_PNG;
    assert(!border_paint(padded,3,0,0)); // corrupt PNG
    unsigned char sample[]={240,40,8,255,10,20,40,128};
    png_image img={.version=PNG_IMAGE_VERSION,.width=1,.height=2,.format=PNG_FORMAT_RGBA};
    assert(png_image_write_to_file(&img,PANEL_PNG,0,sample,0,NULL));
    assert(border_paint(padded,3,0,0));
    uint32_t expected[]={0xf02808,0xf02808,42,0x050a14,0x050a14,43};
    assert(!memcmp(padded,expected,sizeof expected));
    PW=old_w; PH=old_h; top_art=BORDER_OFF;
    unsigned char src[]={160,40,8,255,0,0,0,255};
    assert(!png_write(PANEL_PNG,src,2,1));
    unsigned char *px=art_decode();
    assert(px && art_width==2 && art_height==1 && !memcmp(px,src,8));
    free(px);
    tools_event(&t,256,-1,-1); assert(top_art==BORDER_PNG && !t.error && !border_on());
    tools_event(&t,64,-1,-1); assert(!top_art);
    // Saved numbers survive a restart. Earlier two-number files and unknown values stay safe.
    t.row=4;
    assert(!want_swap);
    tools_event(&t,0,470,68+48*4+20); assert(t.row==4 && want_swap);
    assert(layout_save(EDGE_BOTTOM,BORDER_NAVY,1));
    top_edge=top_art=want_swap=0; layout_read();
    assert(top_edge==EDGE_BOTTOM && top_art==BORDER_NAVY && want_swap);
    const char *const conf[]={"1 0\n","9 99 7\n","-1 -1 -1\n"};
    for(int i=0;i<3;i++) {
        FILE *f=fopen(PANEL_CONF,"w"); assert(f && fputs(conf[i],f)>=0 && !fclose(f));
        layout_read(); assert(top_edge==(i?0:1) && !top_art && !want_swap);
    }
    assert(layout_save(EDGE_CENTER,BORDER_OFF,0));
    test_swap();
    tools_event(&t,1,-1,-1); assert(!t.page);
    unlink(PANEL_PNG);
    puts("PASS independent backlights, brightness limits, top, center and bottom alignment, borders, lower touch geometry and PNG fallback");
}
