// SPDX-License-Identifier: GPL-3.0-or-later
// The Achievements tab with a made-up set. The engine is not linked into this test: these two
// stand in for it (ach-front.h declares them weak).
static int fake_ach_count,fake_ach_all,fake_ach_none,fake_ach_past,fake_ach_resets,fake_ach_fails;
uint32_t peel_ach_count(void) { return (uint32_t)fake_ach_count; }
int peel_ach_item(uint32_t index, struct peel_ach_item *out) {
    static const char *titles[]={"First Steps","Hoarder","포켓몬 도감을 처음부터 끝까지 전부 채운 사람에게 주는 아주 긴 이름의 업적",
        "Deep Diver","图鉴完成","Speedrunner"};
    if(index>=(uint32_t)fake_ach_count || out->size<sizeof *out) return 0;
    memset(out,0,sizeof *out);
    out->size=sizeof *out;
    out->id=index+1;
    out->points=5*(index+1);
    out->unlocked=!fake_ach_none && (fake_ach_all || index==0 || index==4);
    out->unlock_time=out->unlocked?1797552000+(index==4?0:60):0; // the first one came last
    if(fake_ach_past) out->unlock_time=0;
    out->missable=index==3;
    if(index==1) { out->progress_value=37; out->progress_target=100; }
    if(index==2) { out->progress_value=12345678; out->progress_target=100000000; } // long, beside a long title
    snprintf(out->title,sizeof out->title,"%s",titles[index%6]);
    snprintf(out->description,sizeof out->description,index==2?
        "A description long enough to need more than the two lines the box has room for, so that the end of it has to be left out without spilling over the edge of the panel or the line below it.":
        "Finish the tutorial.");
    return 1;
}
int peel_ach_reset_progress(void) {
    if(fake_ach_fails) return 0;
    fake_ach_none=1;
    return ++fake_ach_resets;
}
static uint64_t fake_ach_title(void) { return 0x00040000001B5100ull; }

// Draws into the menu test's image; `bg` is the untouched top panel.
static void ach_menu_check(uint32_t *image,const uint32_t *bg,int w,int h,int lang) {
    assert(tool_pages()==3);                       // not offered without a core that can do it
    ach.title=fake_ach_title;
    assert(tool_pages()==ACH_PAGE);
    for(int state=0;state<11;state++) {
        // 0: no title yet, 1: title without a set, 2: first page, 3: last page with one row,
        // 4: a set that could not be used, 5: a title that never got an ID,
        // 6: only what is locked, on the one that can be missed, 7: the same with nothing left,
        // 8: one that the save was past, 9: asking whether to reset, 10: that failed
        ach.id=state && state!=5?0x00040000001B5100ull:0;
        ach.open=state==2 || state==3 || state>5;
        ach.result=state==1?PEEL_ACH_NO_SET:state==4?PEEL_ACH_BAD_SET:PEEL_ACH_OK;
        ach.waited=state==5?601:0;
        snprintf(ach.error,sizeof ach.error,"%s",state==4?"achievement 3: \"trigger\" can not be read past character 14":"");
        fake_ach_count=ach.open?6:0;
        fake_ach_all=state==7;
        fake_ach_past=state==8;
        ach_list.locked_only=state==6 || state==7;
        ach_list.ask=state>8?state-8:0;
        struct tool_view tools={.page=ACH_PAGE,.row=state==3?5:state==8?4:2};
        tools_draw(&tools,lang);
        assert(image[w*h+pm_u(5)*w+pm_u(5)]==PM_HERO && image[2*w*h-1]==PM_HERO);
        assert(!memcmp(image,bg,w*h*4));
        // Nothing may be drawn over the footer hints or outside the description box.
        assert(image[w*h+pm_u(425)*w+pm_u(320)]==PM_HERO);
        if(state==2) assert(image[w*h+pm_u(ACH_TOP+2*ACH_STEP+3)*w+pm_u(300)]==PM_ACCENT);
        if(state==6) assert(ach_list.n==4 && ach_list.index[2]==3);
        if(state==7) assert(!ach_list.n && ach_list.done==6);
        char capture[80];
        snprintf(capture,sizeof capture,"tools-ach%d-%d-%d.rgb",state,w,lang);
        FILE *out=fopen(capture,"wb");
        assert(out && fwrite(image+w*h,4,w*h,out)==(size_t)w*h && !fclose(out));
    }
    ach.open=1; fake_ach_count=6; fake_ach_all=fake_ach_past=0; ach_list.locked_only=ach_list.ask=0;
    char count[48];
    ach_menu_count(count,sizeof count,lang); assert(!strcmp(count,"2 / 6"));
    struct tool_view t={.page=ACH_PAGE};
    tools_event(&t,32,-1,-1); assert(t.row==1);
    tools_event(&t,64,-1,-1); assert(t.row==0);
    tools_event(&t,128,-1,-1); assert(t.row==5);    // a page on
    tools_event(&t,128,-1,-1); assert(t.row==5);    // and no further
    tools_event(&t,32,-1,-1); assert(t.row==0);     // down wraps
    tools_event(&t,16,-1,-1); assert(t.row==5);     // up wraps
    tools_event(&t,64,-1,-1); assert(t.row==0);     // a page back
    tools_event(&t,0,100,ACH_TOP+ACH_STEP*2+10); assert(t.row==2);   // touch the third row
    tools_event(&t,128,-1,-1); tools_event(&t,0,100,ACH_TOP+ACH_STEP*3+10); assert(t.row==5); // no row there on the last page
    tools_event(&t,0,100,ACH_TOP+10); assert(t.row==5);
    tools_event(&t,256,-1,-1); assert(t.row==5 && t.page==ACH_PAGE);       // A does nothing
    tools_event(&t,512,-1,-1); assert(ach_list.locked_only && ach_list.n==4 && t.row==3); // X: still at the sixth
    tools_event(&t,0,200,445); assert(!ach_list.locked_only && t.row==5);  // the hint can be touched
    t.row=4; tools_event(&t,512,-1,-1); assert(ach_list.index[t.row]==5);  // it is unlocked: the next one
    fake_ach_all=1; tools_event(&t,32,-1,-1); assert(!t.row && !ach_list.n);
    tools_event(&t,512,-1,-1); assert(!ach_list.locked_only && ach_list.n==6);
    fake_ach_all=0;
    fake_ach_count=2; t.row=5; tools_event(&t,0,-1,-1); assert(t.row==1);  // never past the end
    fake_ach_count=6;
    tools_event(&t,2048,-1,-1); assert(t.page==1 && !t.row);               // R1 wraps to the first tab
    tools_event(&t,1024,-1,-1); assert(t.page==ACH_PAGE && t.row==1);      // L1 comes back, to what is next
    ach_list.locked_only=1; ach_menu_open(&t); assert(ach_list.index[t.row]==1);
    ach_list.locked_only=0; fake_ach_all=1; ach_menu_open(&t); assert(!t.row); fake_ach_all=0;
    // A direction that is held goes on after a moment.
    assert(!ach_menu_repeat(32,10) && !ach_menu_repeat(32,10.3) && ach_menu_repeat(32,10.45)==32);
    assert(!ach_menu_repeat(32,10.5) && ach_menu_repeat(32,10.6)==32 && !ach_menu_repeat(0,10.7) && !ach_menu_repeat(256,20));
    // Left while it was held, and opened again with the same button: the wait starts over.
    assert(!ach_menu_repeat(128,30)); ach_menu_open(&t);
    assert(!ach_menu_repeat(128,35) && !ach_menu_repeat(128,35.3) && ach_menu_repeat(128,35.45)==128);
    // Y asks, and only A after that resets. Everything else waits for an answer.
    t.row=5; tools_event(&t,2,-1,-1); assert(ach_list.ask==1 && !fake_ach_resets);
    tools_event(&t,2|32|2048,-1,-1); tools_event(&t,0,100,ACH_TOP+10); tools_event(&t,0,200,445);
    assert(ach_list.ask==1 && t.page==ACH_PAGE && t.row==5 && !fake_ach_resets);
    tools_event(&t,1,-1,-1); assert(!ach_list.ask && t.page==ACH_PAGE && t.row==5 && !fake_ach_resets);
    tools_event(&t,0,520,445); assert(ach_list.ask==1);                    // the hints can be touched
    tools_event(&t,0,520,445); assert(ach_list.ask==1 && !fake_ach_resets);   // a double tap is no answer
    tools_event(&t,0,60,445); assert(!ach_list.ask && t.page==ACH_PAGE);
    tools_event(&t,2,-1,-1); tools_event(&t,1|256,-1,-1); assert(!ach_list.ask && !fake_ach_resets);   // both: no
    fake_ach_fails=1; tools_event(&t,2,-1,-1); tools_event(&t,256,-1,-1); assert(ach_list.ask==2);
    tools_event(&t,0,340,445); assert(ach_list.ask==2);
    tools_event(&t,256,-1,-1); assert(!ach_list.ask && ach_list.done==2); fake_ach_fails=0;
    tools_event(&t,2,-1,-1); ach_menu_open(&t); assert(!ach_list.ask);     // not left open
    tools_event(&t,2,-1,-1); tools_event(&t,0,340,445);
    assert(!ach_list.ask && fake_ach_resets==1 && !ach_list.done && !t.row);
    tools_event(&t,2,-1,-1); tools_event(&t,0,520,445); assert(!ach_list.ask);   // nothing there to reset
    fake_ach_none=fake_ach_resets=0;
    // Only what the save was past: the list opens at the first locked one, not after the last.
    fake_ach_past=1; ach_menu_open(&t); assert(t.row==1); fake_ach_past=0;
    tools_event(&t,1,-1,-1); assert(!t.page);                              // B closes
    fake_ach_count=0; ach.open=0; ach.id=0; ach.title=NULL; ach.result=0; ach.waited=0; ach.error[0]=0;
}
