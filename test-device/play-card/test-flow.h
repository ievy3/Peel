// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the actual menu loop with in-memory panels. Only hardware and input are stubbed.
static const unsigned char* source;
static unsigned event_i;
static int pauses,resumes,scale_check,state_check;
static int fit_check,map_check,renderer_check;
static int resolution_check,tools_check,vulkan_check,restart_check;
static void capture_panel(const char *name,int screen) {
    if(PW!=640)return;
    char file[80];
    snprintf(file,sizeof file,"%s-%s.rgb",name,getenv("PEEL_MENU_LANGUAGE"));
    FILE *f=fopen(file,"wb");
    assert(f && fwrite(m_px+screen*640*480,4,640*480,f)==640*480 && !fclose(f));
}
static void simulate_press(void) {
    if(restart_check) {
        // General > resolution. Y waits for a change, then asks on the Pause tab. B cancels, A restarts.
        switch(event_i++) {
        case 0: return;
        case 1: assert(!relaunch_count()); pad_hit=2048; return;
        case 2: pad_hit=2; return;
        case 3: assert(!relaunch_count()); pad_hit=128; return;
        case 4: assert(relaunch_count()==1); capture_panel("restart-changed",1); pad_hit=512; return;
        case 5: assert(!relaunch_count()); pad_hit=128; return;
        case 6: assert(relaunch_count()==1);
            if(restart_check==3) { t_x=200; t_y=448; t_tap=1; } else pad_hit=2;
            return;
        case 7: assert(!quit_req); capture_panel("restart-confirm",1); pad_hit=restart_check==1?1:256; return;
        case 8: assert(restart_check==1 && !quit_req); capture_panel("restart-pending",1); pad_hit=4; return;
        case 9: pad_hit=4; return;
        case 10: capture_panel("shortcuts",0); pad_hit=4; return;
        case 11: pad_hit=8; return;
        default: assert(0);
        }
    }
    if(tools_check) {
        // Pause > display > align and reset > wireless > media > back twice.
        static const uint16_t commands[]={0,32,32,256,32,32,256,256,2048,2048,1,1};
        assert(event_i<sizeof commands/sizeof commands[0]);
        if(event_i==7) assert(top_edge==EDGE_TOP);
        if(event_i==8) assert(top_edge==EDGE_BOTTOM);
        if(event_i==9 && PW==640) {
            FILE* f=fopen("wireless-en.rgb","wb");
            assert(f && fwrite(m_px+640*480,4,640*480,f)==640*480 && !fclose(f));
        }
        pad_hit=commands[event_i++];
        return;
    }
    if(resolution_check) {
        // General > Internal resolution > Right. Keep Right down across START.
        static const uint16_t seq[]={0,2048,128,8};
        assert(event_i<sizeof seq/sizeof seq[0]);
        if(event_i==2)pad=128;
        if(event_i==3)pad|=8;
        pad_hit=seq[event_i++];
        return;
    }
    if(map_check>=4) {
        // Input > mapping > D-pad > down to C-Stick. Cancel, apply, then reset.
        static const uint16_t choose[]={0,2048,2048,2048,16,256,32,256,32,256,8,8};
        static const uint16_t reset[]={0,2048,2048,2048,16,256,32,512,8,8};
        assert(event_i<(map_check==6?10:12));
        pad_hit=map_check==6?reset[event_i]:map_check==4 && event_i==10?1:choose[event_i];
        event_i++;return;
    }
    if(map_check) {
        // Three right shoulder presses to Controls, up to the last action, A to open,
        // up to Swap, preview, START to save or B to discard, then resume.
        static const uint16_t seq[]={0,2048,2048,2048,16,256,16,256,8,8};
        assert(event_i<sizeof seq/sizeof seq[0]);
        if(event_i==8 && PW==640) {
            FILE* fp=fopen("mapping-pause.rgb","wb");
            assert(fp && m_pitch==PW && fwrite(m_px,4,PW*PH*2,fp)==PW*PH*2 && !fclose(fp));
        }
        pad_hit=event_i==8 && map_check==2?1:seq[event_i];
        event_i++;return;
    }
    if (fit_check) {
        // Open Pause or General, focus Top screen fit, cycle all five choices and resume.
        static const int seq[]={0,1<<5,1<<5,1<<5,1<<7,1<<7,1<<7,1<<7,1<<7,1<<3};
        static const int quick_seq[]={0,1<<11,1<<5,1<<7,1<<7,1<<7,1<<7,1<<7,1<<3};
        int start=fit_check==1?4:3;
        assert(event_i<=start+FIT_N);
        if (event_i>=start) assert(fit_pick==(FIT_STRETCH+event_i-start)%FIT_N);
        if (event_i>=start) {
            int n=fit_check==1?M_N:QUICK_COUNT, sel=fit_check==1?M_FIT:1;
            int page=fit_check==1?PAGE_PAUSE:PAGE_QUICK;
            int row=PH+pm_u(card_row_y(page,n,sel)+card_row_h(page,n,sel)/2);
            assert(m_px[row*m_pitch+pm_u(11)]==PM_ACCENT);
        }
        if (event_i==start+2 && PW==640 && fit_check==1) {
            FILE *fp=fopen("fit-pause.rgb","wb");
            assert(fp && m_pitch==PW && fwrite(m_px,4,PW*PH*2,fp)==PW*PH*2 && !fclose(fp));
        }
        pad_hit=(fit_check==1?seq:quick_seq)[event_i++];
        return;
    }
    // The first poll drops keys pressed before display commit.
    static const int events[]={0,1<<1,1<<11,1<<6,1<<7,1<<2,1<<2,1,1<<9,1,-1,-2,-3,-4};
    assert(event_i<sizeof events/sizeof events[0]);
    int ev=events[event_i++];
    if (state_check) {
        if (event_i==1) return;
        if (state_check==5 || state_check==6) {
            // Connect between confirmation taps, or try Undo in a joined room.
            assert(event_i<=5);
            if (event_i==5) {
                if (PW==640 && state_check==5) {
                    char name[64];
                    snprintf(name,sizeof name,"room-block-%s.rgb",getenv("PEEL_MENU_LANGUAGE"));
                    FILE* f=fopen(name,"wb");
                    assert(f && fwrite(m_px+640*480,4,640*480,f)==640*480 && !fclose(f));
                }
                pad_hit=1;
                return;
            }
            if (event_i==4 && state_check==5) mock_state=1;
            t_x=event_i==2 && state_check==6?410:150;
            t_y=pm_row_y(M_N,event_i==2 && state_check==5?M_SAVE:M_LOAD)+15;
            t_tap=1;
        } else if (state_check==1) {
            // Up wraps to Quit, then Restart, Load and Save.
            assert(event_i<=7);
            if (PW==640 && event_i==6) {
                char name[48];
                snprintf(name,sizeof name,"states-%s.rgb",getenv("PEEL_MENU_LANGUAGE"));
                FILE* f=fopen(name,"wb");
                assert(f && fwrite(m_px+640*480,4,640*480,f)==640*480);
                fclose(f);
            }
            pad_hit=event_i<=5 ? 1<<4 : 1<<8;
        } else if (state_check==7 || state_check==8) {
            // Two taps confirm. B first cancels the warning, then closes.
            assert(event_i<=4);
            if(event_i==2 || state_check==8) {
                t_x=150; t_y=pm_row_y(M_N,M_RESTART)+15; t_tap=1;
            } else pad_hit=1;
        } else if (state_check==4) {
            assert(event_i<=4);
            t_x=event_i==2?410:150;
            t_y=pm_row_y(M_N,M_LOAD)+15;
            t_tap=1;
        } else if (state_check==2) {
            // Touch Save once, then Load twice. Changing rows disarms Save.
            assert(event_i<=4);
            t_x=150; t_y=pm_row_y(M_N,event_i==2?M_SAVE:M_LOAD)+15; t_tap=1;
        } else {
            assert(event_i<=4);
            if (event_i==2) { t_x=150; t_y=pm_row_y(M_N,M_SAVE)+15; t_tap=1; }
            else pad_hit=1;
        }
        return;
    }
    if(vulkan_check) {
        struct card_row api;
        assert(card_get(CARD_API,0,&api));
        assert(api.index==(event_i==9));
        switch(event_i) {
        case 1: return;
        case 2: t_x=320; t_y=30; t_tap=1; return;
        case 3: pad_hit=256; return; // open with A
        case 4:
            assert(m_px[(PH+pm_u(347))*m_pitch+pm_u(550)]==PM_ACCENT);
            if(PW==640) {
                FILE *out=fopen("vulkan-pause.rgb","wb");
                assert(out && fwrite(m_px+PW*PH,4,PW*PH,out)==PW*PH && !fclose(out));
            }
            pad_hit=2048;return; // no tab switch behind the prompt
        case 5: pad_hit=1;return;
        case 6: pad_hit=64;return; // open with Left
        case 7: t_x=320;t_y=30;t_tap=1;return; // ignore outside taps
        case 8: t_x=435;t_y=350;t_tap=1;return;
        case 9: pad_hit=128;return; // OpenGL immediately
        case 10: pad_hit=512;return; // reset
        case 11: pad_hit=8;return;
        default: assert(0);
        }
    }
    if (renderer_check) {
        // Shared bottom scale is above Vert+ on the first advanced page. Crossing a page
        // must not change a neighbouring game override or an advanced switch.
        switch(event_i) {
        case 1: return;
        case 2: t_x=320; t_y=30; t_tap=1; return;
        case 3: t_x=520; t_y=335; t_tap=1; return;
        case 4: assert(picks[2]==5); t_x=580; t_y=card_row_y(PAGE_DETAIL,6,4)+10; t_tap=1; return;
        case 5: assert(picks[2]==1); pad_hit=32; return;
        case 6: pad_hit=16; return;
        case 7: pad_hit=64; return;
        case 8: assert(picks[2]==5); pad_hit=32; return; // Vert+
        case 9: pad_hit=32; return; // next advanced page
        case 10: t_x=520; t_y=85; t_tap=1; return;
        case 11: assert(picks[0]); pad_hit=256; return;
        case 12: assert(!picks[0]); pad_hit=256; return;
        case 13: assert(picks[0]); pad_hit=1; return;
        case 14: assert(m_px[(PH+pm_u(336))*m_pitch+pm_u(11)]==PM_ACCENT);pad_hit=8; return;
        default: assert(0);
        }
    }
    if (scale_check) {
        // Open General > Advice, return to Auto scale, change it by D-pad, touch, A, then reset with X.
        switch (event_i) {
        case 1: return;
        case 2: pad_hit=1<<11; return;
        case 3: t_x=100; t_y=332; t_tap=1; return;
        case 4:
            if(PW==640) {
                FILE *f=fopen("advice-pause-ko.rgb","wb");
                assert(f && fwrite(m_px+640*480,4,640*480,f)==640*480 && !fclose(f));
            }
            pad_hit=1;return;
        case 5: pad_hit=16; return;
        case 6: pad_hit=1<<6; return;
        case 7:
            assert(card_scale_mode(card_profile)==2);
            assert(m_px[(PH+pm_u(61))*m_pitch+pm_u(200)]==PM_ACCENT);
            if (PW==640) {
                FILE* f=fopen("quick-auto-ko.rgb","wb");
                assert(f && fwrite(m_px+640*480,4,640*480,f)==640*480);
                fclose(f);
            }
            t_x=580; t_y=288; t_tap=1; return;
        case 8: assert(card_scale_mode(card_profile)==0); pad_hit=1<<8; return;
        case 9: assert(card_scale_mode(card_profile)==1); pad_hit=1<<9; return;
        case 10: assert(card_scale_mode(card_profile)==0); pad_hit=1; return;
        case 11: pad_hit=1; return;
        default: assert(0);
        }
    }
    if (trial_available && event_i==2) {
        assert(meter.phase==TR_IDLE);
        if (trial_available==1) pad_hit=1<<12;
        else { t_x=491; t_y=88; t_tap=1; }
        return;
    }
    if (ev>=0) { pad_hit=ev; return; }
    // General tab, set FPS, Back, Resume. The final touch remains down until released.
    const int positions[][2]={{160,30},{580,188},{50,445},{80,88}};
    t_x=positions[-ev-1][0]; t_y=positions[-ev-1][1];
    t_tap=1; t_down=ev==-4;
}
static int make_panel(int w,int h) {
    m_pitch=w;
    m_px=calloc((size_t)w*h,4);
    assert(m_px);
    return 0;
}
#define glBindFramebuffer(...) ((void)0)
#define read_frame(slot,target) memcpy(target,source,(size_t)FW*FH*4)
#define volume(x) 50
#define bright(x) 50
#define battery_pct() 70
#define m_make_wh(w,h) make_panel(w,h)
#define m_make() make_panel(FW,FH)
#define m_free() do { free(m_px); m_px=NULL; } while (0)
#define audio_pause(on) do { if (on) pauses++; else resumes++; } while (0)
#define platform_menu_present(hires,shown,cursor) 0
#define layout_apply(b) ((void)0)
#define commit_game(b) ((void)0)
#define platform_resume(src,hires,shown) ((void)0)
#define input_poll() simulate_press()
#define stdin_poll() ((void)0)
#define poll(...) ((void)0)
#define menu_run simulate_menu
#include "menu-loop.inc"
#undef menu_run
#undef platform_menu_present
#undef platform_resume

static int key_step,key_restore,key_cancel_case;
static void simulated_keyboard_press(void) {
    switch(key_step++) {
    case 0: pad_hit=8; t_tap=1; return; // stale START and touch when first visible
    case 1:
        assert(keyboard_display(0)->used==4);
        if(key_cancel_case){pad_hit=4;return;}
        t_x=45;t_y=175;t_tap=1;return;
    case 2:
        assert(!strcmp(keyboard_display(0)->tail,"Peelq"));
        t_x=460;t_y=411;t_tap=1;t_down=1;return;
    default:assert(0);
    }
}
#undef input_poll
#undef commit_game
#define input_poll() simulated_keyboard_press()
#define commit_game(b) do {assert((b)==0);key_restore++;} while(0)
#define keyboard_run simulate_keyboard
static int simulate_plane_error;
#define keyboard_plane() simulate_plane_error
#include "keyboard-loop.inc"
#undef keyboard_plane
#undef keyboard_run
#undef input_poll
#undef commit_game
static void test_keyboard_flow(void) {
    extern void keyboard_fixture(int);
    for(int w=640;w<=1024;w+=384)for(key_cancel_case=0;key_cancel_case<2;key_cancel_case++) {
        PW=w;PH=w*3/4;key_step=key_restore=0;
        t_down=menu_touch_block=resume_mask=0;
        keyboard_fixture(0);
        simulate_keyboard();
        assert(!keyboard_pending() && !quit_req && !m_px && !pm_ft.lib);
        assert(key_restore==1 && key_step==(key_cancel_case?2:3));
        assert(!pad_hit && !t_tap && !resume_mask && menu_touch_block==!key_cancel_case);
        keyboard_fixture(-1);
    }
    t_down=menu_touch_block=resume_mask=0;
    keyboard_fixture(9);
    simulate_plane_error=1;
    simulate_keyboard();
    assert(keyboard_pending() && !quit_req && !m_px && !pm_ft.lib);
    simulate_plane_error=0;
    key_step=key_restore=key_cancel_case=0;
    assert(!strcmp(keyboard_display(0)->tail,"Peel"));
    simulate_keyboard();
    assert(!keyboard_pending() && !quit_req && key_restore==1);
    keyboard_fixture(-1);
    // A prompt that can never be shown gives up after 40 retries and stops,
    // leaving the request pending so the quit-time quick save is skipped.
    keyboard_fixture(9);
    simulate_plane_error=1;
    int tries=0;
    while(!quit_req && tries<45){simulate_keyboard();tries++;}
    assert(quit_req && tries==41 && keyboard_pending() && !m_px && !pm_ft.lib);
    simulate_plane_error=0;quit_req=0;
    key_step=key_restore=key_cancel_case=0;
    simulate_keyboard();
    assert(!keyboard_pending() && !quit_req && key_restore==1);
    keyboard_fixture(-1);
    puts("PASS mandatory keyboard survives display failure without quitting");
    puts("PASS keyboard that never appears stops after 40 retries with the request pending");
    puts("PASS SWKBD modal loop, stale input, touch typing, confirm, cancel and game restore");
}

static void test_flow(const char* profile,const char* fonts,const unsigned char* pixels) {
    source=pixels;
    b_front=0; FW=400; FH=480;
    t_maxx=640; t_maxy=480;
    game_path="Demo.3ds"; card_profile=profile;
    FILE *rom=fopen(game_path,"wb");
    assert(rom && fputs("fixture",rom)>=0 && !fclose(rom));
    refresh_slots();
    assert(slots_ready && slots.latest<0);
    FILE *state=fopen(slots.item[0].path,"wb");
    assert(state && fputs("fixture",state)>=0 && !fclose(state));
    refresh_slots();
    assert(slots.latest==0 && slots.item[0].bytes && !slots.item[1].bytes);
    setenv("PEEL_MENU_FONTS",fonts,1);
    setenv("PEEL_MENU_LANGUAGE","ko",1);
    unsetenv("PEEL_MENU_STYLE");
    unsetenv("PEEL_MENU_DUMP");
    test_keyboard_flow();
    for (int i=0;i<10;i++) {
        PW=i==9?1024:640; PH=PW*3/4;
        event_i=0; t_down=menu_touch_block=0;
        simulate_menu();
        assert(event_i==14 && !quit_req && !resume_mask && menu_touch_block);
        assert(pauses==i+1 && resumes==i+1 && !m_px && !pm_ft.lib);
        assert(fps_on==(i+1)%4);
    }
    for (int w=640;w<=1024;w+=384) for (fit_check=1;fit_check<=2;fit_check++) {
        PW=w;PH=w*3/4; event_i=0; t_down=menu_touch_block=0;
        fit_mode=fit_pick=fit_shown=FIT_STRETCH;
        setenv("PEEL_MENU_LANGUAGE","ko",1);
        simulate_menu();
        assert(!quit_req && fit_pick==FIT_STRETCH && !m_px);
    }
    fit_check=0;
    tools_check=1;
    setenv("PEEL_MENU_LANGUAGE","en",1);
    for(int w=640;w<=1024;w+=384) {
        PW=w; PH=w*3/4; event_i=t_down=menu_touch_block=0;
        simulate_menu();
        assert(event_i==12 && !quit_req && !m_px && top_edge==EDGE_BOTTOM && layout_dirty);
        assert(layout_save(EDGE_CENTER,BORDER_OFF,0));
    }
    tools_check=0;
    setenv("PEEL_MENU_LANGUAGE","ko",1);
    puts("PASS F menu through display tools, wireless, media and back on both panel sizes");
    puts("PASS Stretch to Crop to Half-way to 16:10 to Aspect to Stretch via Pause and General on both panels");
    card_profile="./resume-check.conf";
    resolution_check=1;
    event_i=t_down=menu_touch_block=0;
    simulate_menu();
    assert(event_i==4 && resume_mask==(128|8));
    set_bit(3,0);
    stick[0]=-32767;
    set_bit(8,1);
    game_input_poll();
    assert(mapped.x==-32767 && mapped.buttons==256 && resume_mask==128);
    set_bit(7,0);
    set_bit(7,1); // release and repress before the next game poll
    game_input_poll();
    assert(mapped.buttons==(256|128) && !resume_mask);
    set_bit(7,0);set_bit(8,0);stick[0]=0;
    game_input_poll();
    resolution_check=pad_hit=0;
    struct card_row changed;
    assert(card_open(card_profile) && card_get(0,0,&changed) && changed.custom);
    card_close();
    card_profile=profile;
    puts("PASS resolution change with overlapping buttons, immediate stick and same-poll repress");
    static const char *const named[]={"en","ko","zh-cn","zh-hant"};
    for(int n=0;n<4;n++) for(restart_check=1;restart_check<=3;restart_check++) {
        PW=restart_check==2?1024:640; PH=PW*3/4;
        setenv("PEEL_MENU_LANGUAGE",named[n],1);
        char path[64]; snprintf(path,sizeof path,"./restart-%d-%d.conf",n,restart_check);
        card_profile=path; event_i=t_down=menu_touch_block=0;
        FILE *made=fopen(path,"wb"); assert(made && !fclose(made));
        simulate_menu();
        assert(event_i==(restart_check==1?12:8) && restart_game==(restart_check!=1) && quit_req==restart_game);
        restart_game=quit_req=0;
    }
    restart_check=0; pad_hit=0;
    card_profile=profile;
    setenv("PEEL_MENU_LANGUAGE","ko",1);
    puts("PASS changed settings, Y and touch restart confirmation, cancel, X reset and shortcut list in four languages");
    trial_available=1; meter.invalid=0; event_i=0; t_down=menu_touch_block=0;
    simulate_menu();
    assert(event_i==2 && meter.phase==TR_ARMED);
    trial_available=2; meter.phase=TR_IDLE; event_i=0; t_down=menu_touch_block=0;
    simulate_menu();
    assert(event_i==2 && meter.phase==TR_ARMED);
    trial_available=0;
    const char* languages[]={"en","ko","zh-cn","zh-hant"};
    for (int lang=0;lang<4;++lang) for (int i=1;i<=3;++i) {
        PW=i==1?640:1024; PH=PW*3/4;
        setenv("PEEL_MENU_LANGUAGE",languages[lang],1);
        setenv("PEEL_THEME",i==2?"light":"dark",1);
        mock_state=i==1?2:0; // saving stays available while connected
        state_check=i; event_i=0; t_down=menu_touch_block=0;
        simulate_menu();
        assert(!quit_req && !m_px && !pm_ft.lib);
        assert(pm_light==(i==2));
        assert(state_action==(i==1?M_SAVE:i==2?M_LOAD:0));
        assert(event_i==(i==1?7:4));
    }
    for(int i=7;i<=8;++i) {
        state_check=i; event_i=0; t_down=menu_touch_block=0;
        simulate_menu();
        assert(restart_game==(i==8) && quit_req==(i==8) && !manual_quit && !state_action);
        restart_game=quit_req=0;
    }
    setenv("PEEL_MENU_LANGUAGE","ko",1);
    state_check=0;
    puts("PASS save, load, row change, touch confirmation and B cancellation");
    assert(undo_info.dir[0] && !undo_info.bytes);
    assert(mkdir(undo_info.dir,0755)==0);
    FILE *backup=fopen(undo_info.path,"wb");
    assert(backup && fputs("undo",backup)>=0 && !fclose(backup));
    for (int lang=0;lang<4;++lang) for (int i=5;i<=6;++i) {
        PW=i==5?640:1024; PH=PW*3/4;
        setenv("PEEL_MENU_LANGUAGE",languages[lang],1);
        state_check=i; event_i=0; t_down=menu_touch_block=undo_selected=0;
        mock_state=i==5?0:2;
        simulate_menu();
        assert(event_i==5 && !state_action && !quit_req && undo_selected==(i==6));
        note.until=0;
        assert(block_room_restore(M_LOAD) && note.until>0 && note.w>0);
        note.until=0;
        mock_leave();
        assert(!block_room_restore(M_LOAD) && !note.until);
    }
    puts("PASS wireless blocks confirmation, Undo and direct restore in four languages, permits save and return after leave");
    setenv("PEEL_MENU_LANGUAGE","ko",1);
    undo_selected=0;
    state_check=4; event_i=0; t_down=menu_touch_block=0;
    simulate_menu();
    assert(state_action==M_LOAD && undo_selected && state_slot==0);
    state_check=state_action=undo_selected=0;
    puts("PASS left from Load slot 1 selects Undo, double touch confirms");
    assert(card_open(profile) && card_adjust(4,0) && card_adjust(0,-1));
    card_close();
    vulkan_check=1;
    for(int w=640;w<=1024;w+=384) {
        PW=w; PH=w*3/4; event_i=0; t_down=menu_touch_block=0;
        simulate_menu();
        assert(event_i==11 && !quit_req);
    }
    vulkan_check=0;
    puts("PASS pause Vulkan confirmation, blocked tab changes, cancel and touch approval");
    renderer_check=1;
    for(int w=640;w<=1024;w+=384) {
        PW=w; PH=w*3/4; event_i=0; t_down=menu_touch_block=0;
        simulate_menu();
        assert(event_i==14 && !quit_req && card_half_override(profile)==-1);
    }
    renderer_check=0;
    puts("PASS GLES tap, cross-section D-pad navigation and shared option isolation");
    scale_check=1;
    for (int w=640;w<=1024;w+=384) {
        PW=w; PH=w*3/4; event_i=0; t_down=menu_touch_block=0;
        simulate_menu();
        assert(event_i==11 && !quit_req && card_scale_mode(profile)==0);
    }
    assert(card_open(profile) && card_adjust(0,1));
    puts("PASS General advice, return to Auto scale, touch step, A change, X restore and next-launch persistence");
    card_close();
    scale_check=0;
    unsetenv("PEEL_MAP_TITLE");
    for(map_check=1;map_check<=3;map_check++){
        PW=map_check==2?1024:640;PH=PW*3/4;
        event_i=0;t_down=menu_touch_block=0;
        simulate_menu();
        assert(event_i==10 && map_controls.wait_neutral);
        struct button_map saved;
        map_read_profile(card_profile,&saved);
        assert(saved.target[0]==(map_check==3?MAP_STICK:MAP_DPAD));
        assert(!memcmp(&saved,&map_controls.config,sizeof saved));
    }
    PW=1024;PH=768;
    map_controls.right_disabled=1;
    refresh_stick_role();
    bool updated=false;
    env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated);
    for(map_check=4;map_check<=6;map_check++){
        event_i=0;t_down=menu_touch_block=0;
        simulate_menu();
        struct button_map saved;
        map_read_profile(card_profile,&saved);
        assert(saved.target[0]==MAP_STICK && saved.target[1]==(map_check==5?MAP_CSTICK:MAP_DPAD));
        assert(!memcmp(&saved,&map_controls.config,sizeof saved));
        assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && updated==(map_check!=4));
        assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && !updated);
    }
    map_check=0;
    puts("PASS in-game D-pad C-Stick cancel, save, reopen and reset");
    puts("PASS in-game mapping via physical buttons, apply, cancel and reopen at both sizes");
    puts("PASS 10 simulated pause cycles, pin, L/R, X, Select, B, touch and input suppression");
}
