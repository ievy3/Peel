// SPDX-License-Identifier: GPL-3.0-or-later
static void test_display(void) {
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
    assert(top_edge && !top_art && !t.error);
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
    fit_mode=FIT_ASPECT;
    tools_event(&t,64,-1,-1);
    assert(!top_edge);
    t.row=3;
    tools_event(&t,256,-1,-1);
    assert(!top_art && t.error==3);
    unsigned char src[]={160,40,8,255,0,0,0,255};
    assert(!png_write(PANEL_PNG,src,2,1));
    unsigned char *px=art_decode();
    assert(px && art_width==2 && art_height==1 && !memcmp(px,src,8));
    free(px);
    tools_event(&t,256,-1,-1); assert(top_art && !t.error);
    tools_event(&t,256,-1,-1); assert(!top_art);
    tools_event(&t,1,-1,-1); assert(!t.page);
    unlink(PANEL_PNG);
    puts("PASS independent backlights, brightness limits, top alignment, lower touch geometry and PNG fallback");
}
