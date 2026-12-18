// SPDX-License-Identifier: GPL-3.0-or-later
// The Achievements tab with a made-up set. The engine is not linked into this test: these two
// stand in for it (ach-front.h declares them weak).
static int fake_ach_count;
uint32_t peel_ach_count(void) { return (uint32_t)fake_ach_count; }
int peel_ach_item(uint32_t index, struct peel_ach_item *out) {
    static const char *titles[]={"First Steps","Hoarder","포켓몬 도감을 처음부터 끝까지 전부 채운 사람에게 주는 아주 긴 이름의 업적",
        "Deep Diver","图鉴完成","Speedrunner"};
    if(index>=(uint32_t)fake_ach_count || out->size<sizeof *out) return 0;
    memset(out,0,sizeof *out);
    out->size=sizeof *out;
    out->id=index+1;
    out->points=5*(index+1);
    out->unlocked=index==0 || index==4;
    out->unlock_time=out->unlocked?1797552000:0;
    if(index==1) { out->progress_value=37; out->progress_target=100; }
    if(index==2) { out->progress_value=12345678; out->progress_target=100000000; } // long, beside a long title
    snprintf(out->title,sizeof out->title,"%s",titles[index%6]);
    snprintf(out->description,sizeof out->description,index==2?
        "A description long enough to need more than the two lines the box has room for, so that the end of it has to be left out without spilling over the edge of the panel or the line below it.":
        "Finish the tutorial.");
    return 1;
}
static uint64_t fake_ach_title(void) { return 0x00040000001B5100ull; }

// Draws into the menu test's image; `bg` is the untouched top panel.
static void ach_menu_check(uint32_t *image,const uint32_t *bg,int w,int h,int lang) {
    assert(tool_pages()==3);                       // not offered without a core that can do it
    ach.title=fake_ach_title;
    assert(tool_pages()==ACH_PAGE);
    for(int state=0;state<6;state++) {
        // 0: no title yet, 1: title without a set, 2: first page, 3: last page with one row,
        // 4: a set that could not be used, 5: a title that never got an ID
        ach.id=state && state<5?0x00040000001B5100ull:0;
        ach.open=state==2 || state==3;
        ach.result=state==1?PEEL_ACH_NO_SET:state==4?PEEL_ACH_BAD_SET:PEEL_ACH_OK;
        ach.waited=state==5?601:0;
        snprintf(ach.error,sizeof ach.error,"%s",state==4?"achievement 3: \"trigger\" can not be read past character 14":"");
        fake_ach_count=state==2?6:state==3?5:0;
        struct tool_view tools={.page=ACH_PAGE,.row=state==3?4:2};
        tools_draw(&tools,lang);
        assert(image[w*h+pm_u(5)*w+pm_u(5)]==PM_HERO && image[2*w*h-1]==PM_HERO);
        assert(!memcmp(image,bg,w*h*4));
        // Nothing may be drawn over the footer hints or outside the description box.
        assert(image[w*h+pm_u(425)*w+pm_u(320)]==PM_HERO);
        char capture[80];
        snprintf(capture,sizeof capture,"tools-ach%d-%d-%d.rgb",state,w,lang);
        FILE *out=fopen(capture,"wb");
        assert(out && fwrite(image+w*h,4,w*h,out)==(size_t)w*h && !fclose(out));
    }
    ach.open=1; fake_ach_count=6;
    struct tool_view t={.page=ACH_PAGE};
    tools_event(&t,32,-1,-1); assert(t.row==1);
    tools_event(&t,128,-1,-1); assert(t.row==5);    // a page on
    tools_event(&t,128,-1,-1); assert(t.row==5);    // and no further
    tools_event(&t,32,-1,-1); assert(t.row==0);     // down wraps
    tools_event(&t,16,-1,-1); assert(t.row==5);     // up wraps
    tools_event(&t,64,-1,-1); assert(t.row==1);     // a page back
    tools_event(&t,64,-1,-1); assert(t.row==0);
    tools_event(&t,0,100,68+55*2+10); assert(t.row==2);   // touch the third row
    tools_event(&t,128,-1,-1); tools_event(&t,0,100,68+55*3+10); assert(t.row==5); // no row there on the last page
    tools_event(&t,0,100,68+10); assert(t.row==4);
    tools_event(&t,256,-1,-1); assert(t.row==4 && t.page==ACH_PAGE);       // A does nothing
    fake_ach_count=2; tools_event(&t,0,-1,-1); assert(t.row==1);           // never past the end
    tools_event(&t,2048,-1,-1); assert(t.page==1 && !t.row);               // R1 wraps to the first tab
    tools_event(&t,1024,-1,-1); assert(t.page==ACH_PAGE);                  // L1 comes back
    tools_event(&t,1,-1,-1); assert(!t.page);                              // B closes
    fake_ach_count=0; ach.open=0; ach.id=0; ach.title=NULL; ach.result=0; ach.waited=0; ach.error[0]=0;
}
