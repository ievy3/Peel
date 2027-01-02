// SPDX-License-Identifier: GPL-3.0-or-later
static int test_pad_ioctl(int,unsigned long,void*);
#define PEEL_PAD_IOCTL test_pad_ioctl
#define PEEL_BL_ROOT "lights"
#define PEEL_LAYOUT_ROOT "data/peel"
#define STORM_FILE "peel-planes"
#ifdef PEEL_BACKGROUND_SAVE // the Android app's parts of peel.c
#define PEEL_PHONE_MOTION phone_motion
#define PEEL_CAMERA_FILE "mine.png"
static int phone_motion(unsigned,float*);
#endif
#define main emulate
#include "peel.c"
#undef main
#include <assert.h>

static int fake_file(const char *path) { return 1; }
static int fake_reader(void) { return 1; }
static int idle_reader(void) { return 0; }
static void fake_remove_tag(void) {}
static void fake_bind(unsigned target,unsigned name) {}
static void fake_flag(unsigned value) {}
static void fake_color(float r,float g,float b,float a) {}
static int rectangles;
static void check_hud(int x,int y,int w,int h) {
    int cut=top_cut(fit_mode);
    assert(x>=0 && w>0 && x+w<=FW && h>0 && y+h<=FH+bufs[cur].hud_rows);
    if(bufs[cur].hud_rows) assert(y>=FH);
    else assert(x>=cut && x+w<=FW-cut && y>=FH-FW*240/400);
    if(!rectangles++) {
        if(bufs[cur].hud_rows) assert(x==0 && y==FH && h==bufs[cur].hud_rows);
        else assert(x-cut<=FW/200+1 && FH-y-h<=FW/200+1);
    }
}
static struct plugin_report_v1 plugin_run={.version=1,.state=1};
static int plugin_fixture(struct plugin_report_v1 *r) {
    plugin_run.size=sizeof plugin_run;*r=plugin_run;return 0;
}
static unsigned hud_status, hud_reads;
static unsigned read_hud_status(void) { ++hud_reads; return hud_status; }

static void test_live_scale(void) {
    const struct overlay_temps none={-1,-1};
    const unsigned sequence[]={1, 7, 15, 7|192, 3|192|(4u<<16), 16, 0};
    FW=400; FH=480; PW=640; PH=480; fit_mode=FIT_ASPECT;
    hud_capacity=0; fps_on=1; vk_direct=1; top_edge=EDGE_TOP; scale_status=read_hud_status;
    for (unsigned i=0;i<sizeof sequence/sizeof sequence[0];++i) {
        hud_status=sequence[i];
        hud_reads=0;
        fps_draw(60,60,60);
        assert(hud_reads==1 && ov_layer[0].on);
        struct overlay_text t=overlay_glyphs(60,100,none,hud_status,0);
        assert(ov_layer[0].w==(4*t.count+1)*2);
        if (!(hud_status&1)) {
            assert(t.count==13 && t.top_at<0 && t.bottom_at<0);
            continue;
        }
        assert(t.count==27 && t.top_at==14 && t.bottom_at==21);
        for (int bottom=0;bottom<2;++bottom) {
            int pos=bottom?t.bottom_at:t.top_at;
            int reduced=hud_status&(bottom?4u:8u);
            assert(t.glyph[pos+1]==(reduced?075557:022222) && t.glyph[pos+2]==000002);
            assert(t.glyph[pos+3]==(reduced?071111:075557));
            assert(t.glyph[pos+4]==(reduced?074717:075557) && t.glyph[pos+5]==005250);
            // Read the center of the arrow in the real Vulkan overlay buffer.
            int stride=ov_layer[0].w;
            int pixel=2*stride+(4*pos+1)*2;
            unsigned color=reduced?0xff2985ffu:0xffffffffu;
            assert(ov_layer[0].px[pixel]==color);
            assert(ov_layer[0].px[pixel+(bottom?6:2)*stride-2]==color);
            assert(ov_layer[0].px[pixel+(bottom?2:6)*stride-2]==0xff000000u);
        }
    }
    const char* labels[]={"0.75x","1x","1.25x","1.5x","1.75x","2x"};
    const uint16_t digits[]={075557,022222,071747,071717,055711,074717,074757,071111,075757,075717};
    for (unsigned top=4;top<=8;++top) for (unsigned lower=3;lower<=top;++lower) {
        unsigned flags=1u|(top<<8)|(lower<<12)|(lower<top?4u:0);
        struct overlay_text t=overlay_glyphs(60,100,none,flags,0);
        for (int bottom=0;bottom<2;++bottom) {
            int pos=bottom?t.bottom_at:t.top_at;
            unsigned q=bottom?lower:top;
            assert(!strcmp(scale_label(flags,bottom),labels[q-3]));
            assert(t.glyph[pos+1]==digits[q*25/100]);
            assert(t.glyph[pos+3]==digits[q*25/10%10] && t.glyph[pos+4]==digits[q*25%10]);
        }
    }
    // Vulkan must publish a label to exactly one destination. These rows
    // are separate KMS buffers, not an extension of the game's framebuffer.
    static uint32_t pixels[1024*160],copy[OV_PX];
    int box[4];
    for(PW=640;PW<=1024;PW+=384) {
        PH=PW*3/4;
        for(top_edge=0;top_edge<EDGE_N;top_edge++) for(fit_mode=0;fit_mode<FIT_N;fit_mode++) {
            int x,y,w,h;
            panel_rect(0,&x,&y,&w,&h);
            for(FW=300;FW<=800;FW+=100) for(fps_on=3;fps_on;--fps_on) {
                FH=FW*480/400;
                fps_draw(60,60,60);
                int n=peel_vk_overlay_v1(0,box,copy,OV_PX);
                assert(!frame_margin(cur) && ov_layer[0].on && ov_layer[0].bar==y);
                if(!y) { assert(n>0 && box[1]>=0); continue; }
                assert(!n && ov_layer[0].y+ov_layer[0].h<=y && ov_layer[0].x+ov_layer[0].w<=PW);
                struct border_surface s={.px=pixels,.height=y,.stride=PW};
                bar_paint(&s);
                int gold=0;
                for(int j=0;j<y*PW;j++) if(pixels[j]==0xffd91a) gold++;
                assert(gold);
            }
        }
    }
    top_edge=EDGE_CENTER; fit_mode=FIT_ASPECT; FW=400; FH=480; PW=640; PH=480;
    hud_refused=1; fps_on=1; fps_draw(60,60,60);
    assert(peel_vk_overlay_v1(0,box,copy,OV_PX)>0);
    hud_refused=0;
    ov_off(0); vk_direct=0; scale_status=NULL; fps_on=0;
    puts("PASS live upper/lower scale, reduction and recovery, inactive status, Vulkan pixels");
}

static void test_fps_meter(void) {
    struct fps_meter m={0};
    fps_sample(&m,1,60,1,30);
    assert(m.game<0 && m.rate<0);
    fps_sample(&m,2,120,1,60);
    assert(m.game==30 && m.rate==60);
    struct overlay_temps none={-1,-1};
    struct overlay_text t=overlay_glyphs(m.game,100,none,0,0);
    const uint16_t expected[]={071717,075557,074744,075744,074717,0,
                               074747,057755,055557,022222,075557,075557,051245};
    assert(t.count==13 && t.speed_at==6 && !memcmp(t.glyph,expected,sizeof expected));
    fps_sample(&m,3,180,1,120);
    assert(m.game==60 && m.rate==60);
    fps_sample(&m,5,240,1,150);
    assert(m.game==15 && m.rate==30);
    fps_sample(&m,6,300,1,150);
    assert(m.game==0 && m.rate==60);
    fps_sample(&m,7,360,1,2); // reset
    assert(m.game<0 && m.rate==60);
    fps_sample(&m,8,420,0,0); // unavailable
    assert(m.game<0 && m.rate==60);
    t=overlay_glyphs(m.game,100,none,0,0);
    assert(t.glyph[0]==000700 && t.glyph[1]==000700);
    fps_sample(&m,9,480,1,62);
    assert(m.game<0 && m.rate==60);
    m.frame=0; // paused or toggled
    fps_sample(&m,99,540,1,92);
    assert(m.game<0 && m.rate<0);
    fps_sample(&m,100,660,1,152);
    assert(m.game==60 && m.rate==120);
    puts("PASS game FPS, emulation speed, unavailable counters, pause and fast-forward");
}

static void test_hud(void) {
    test_fps_meter();
    unsetenv("PEEL_3GX");assert(!plugin_start_status());
    setenv("PEEL_3GX","/tmp/demo.3gx",1);
    assert(plugin_start_status()==14);
    plugin_status=plugin_fixture;
    assert(plugin_start_status()==16);
    plugin_run.state=2;plugin_run.active=plugin_run.matches=1;
    assert(!plugin_start_status() && !plugin_state_notice());
    plugin_run.active=plugin_run.matches=0;
    assert(plugin_state_notice()==17);
    plugin_run.state=3;plugin_run.reason=7;plugin_run.active=1;
    assert(plugin_start_status()==7 && plugin_state_notice()==15);
    assert(!plugin_rejected(15,7));
    plugin_run.reason=13;assert(plugin_start_status()==13);
    assert(plugin_rejected(0,13) && !plugin_rejected(1,0) && plugin_rejected(15,0));
    plugin_status=NULL;unsetenv("PEEL_3GX");
    glBindFramebuffer=fake_bind;glEnable=glDisable=glClear=fake_flag;
    glClearColor=fake_color;glScissor=check_hud;
    for(PW=640;PW<=1024;PW+=384) {
        PH=PW*3/4;
        for(FW=300;FW<=1600;FW+=100) {
            FH=FW*480/400;
            hud_capacity=margin_capacity(FW);
            for(fit_mode=0;fit_mode<FIT_N;fit_mode++) {
                for(fps_on=1;fps_on<=3;fps_on++) {
                    for (int automatic=0;automatic<=1;++automatic) {
                        scale_status=automatic?read_hud_status:NULL;
                        hud_status=15; hud_reads=0;
                        rectangles=0; fps_draw(120,120,60);
                        assert(rectangles>1 && hud_reads==(unsigned)automatic);
                    }
                    scale_status=NULL;
                    int n=frame_margin(cur);
                    if(fit_mode==FIT_16_10) {
                        int x,y,w,h;
                        panel_rect(0,&x,&y,&w,&h);
                        assert(!x && w==PW && h*16==PW*10 && y*2+h==PH && !top_cut(fit_mode));
                        panel_rect(1,&x,&y,&w,&h);
                        assert(!x && !y && w==PW && h==PH);
                    }
                    if(fit_mode==FIT_HALF || fit_mode==FIT_ASPECT || fit_mode==FIT_16_10)
                        assert(n>0 && n<=hud_capacity);
                    else assert(!n);
                }
            }
        }
    }
    fit_mode=FIT_ASPECT;FW=400;FH=480;PW=640;PH=480;
    hud_capacity=margin_capacity(FW);hud_refused=1;rectangles=0;fps_draw(60,60,60);
    assert(!frame_margin(cur));hud_refused=fps_on=0;
    test_live_scale();
    puts("PASS HUD margin and fallback, all five fits, two LCD sizes, 0.75x to 4x");
}
#include "test-top-panel.h"
#include "test-display.h"
#include "test-room.h"
#include "test-ach.h"
#include "test-flow.h"
#include "test-tilt.h"

static unsigned expanded_frame(void) { return 1; }
static void test_fit_notice(const char *fonts) {
    int fds[2];
    assert(!pipe2(fds,O_NONBLOCK));
    pad_fd[0]=fds[0]; n_pad=1;
    setenv("PEEL_MENU_FONTS",fonts,1);
    const char *langs[]={"en","ko","zh-cn","zh-hant"};
    for(int l=0;l<4;l++) {
        setenv("PEEL_MENU_LANGUAGE",langs[l],1);
        FW=l%2?300:400; FH=FW*480/400;
        screen_fit_set(FIT_ASPECT);
        fit_shown=FIT_ASPECT;
        assert(!fit_notice_pending);
        tilt_event(fds[1],BTN_MODE,1);
        for(int i=1;i<=FIT_N;i++) {
            note.until=0;
            tilt_event(fds[1],BTN_THUMBL,1);
            tilt_event(fds[1],BTN_THUMBL,0);
            assert(fit_notice_pending && fit_mode==i%FIT_N && !(pad&(1u<<14)));
            notice_fit();
            assert(fit_notice_pending && !note.until);
            fit_shown=fit_mode;
            double start=now();
            notice_fit();
            assert(!fit_notice_pending && note.dirty && note.until>=start+1.5 && note.until<=now()+1.7);
            assert(note.w>0 && note.w<=FW-2*top_cut(fit_mode) && note.h>0);
        }
        tilt_event(fds[1],BTN_MODE,0);
    }
    screen_fit_next(); screen_fit_next();
    assert(fit_pick==FIT_CROP);
    fit_mode=fit_shown=FIT_ASPECT; // Display refused the new rectangles.
    notice_fit();
    assert(!fit_notice_pending && note.until>now());
    int w=note.w;
    uint32_t pixels[NOTE_W*NOTE_H];
    memcpy(pixels,note.pixels,sizeof pixels);
    notice_render(0,0,0,0,card_live_value(1,FIT_ASPECT,notice_language()));
    assert(w==note.w && !memcmp(pixels,note.pixels,w*note.h*sizeof *pixels));
    note.until=0;
    vert_status=expanded_frame;
    fit_mode=fit_shown=FIT_STRETCH;
    fit_pick=FIT_CROP;
    screen_fit_next();
    assert(fit_pick==FIT_CROP && fit_mode==FIT_STRETCH && fit_notice_pending);
    notice_fit();
    assert(!fit_notice_pending && note.until>now());
    vert_status=NULL;
    screen_fit_set(FIT_ASPECT);
    note.until=0;
    struct volume_watch v={.path="osd-fixture"};
    FILE *f=fopen(v.path,"w");assert(f);fputs("volume 50\n",f);fclose(f);
    assert(volume_change(&v,1)==-1 && volume_change(&v,0)==-1);
    for(int n=0;n<=100;n+=50) {
        f=fopen(v.path,"w");assert(f);fprintf(f,"volume %d\n",n);fclose(f);
        v.stamp.tv_sec=0;volume_tick(&v,now()+n);
        assert(note.volume && note.until && v.value==n && volume_change(&v,0)==-1);
    }
    const char *bad[]={"brightness 60\n","volume -1\n","volume 101\n","volume 10x\n","volume 3"};
    for(int i=0;i<5;i++) {
        f=fopen(v.path,"w");assert(f);fputs(bad[i],f);fclose(f);
        v.stamp.tv_sec=0;assert(volume_change(&v,0)==-1);
    }
    unlink(v.path);
    puts("PASS volume notice, startup suppression, mute, rapid changes and malformed records");
    note.until=0; fit_pick=FIT_ASPECT; need_rects=0; meter.invalid=0;
    FW=400; FH=480; n_pad=0; close(fds[0]); close(fds[1]);
    unsetenv("PEEL_MENU_FONTS"); unsetenv("PEEL_MENU_LANGUAGE");
    puts("PASS F + L3 top notice, five fits, four languages, rapid cycling and display fallback");
}

static int snapshot_keys[4],snapshot_x,snapshot_hat;
static int test_pad_ioctl(int fd,unsigned long req,void *target) {
    if(req==EVIOCGKEY(KEY_MAX/(8*sizeof(long))*sizeof(long)+sizeof(long))) {
        for(int i=0;i<4;i++)if(snapshot_keys[i]) {
            int c=snapshot_keys[i];
            ((unsigned long*)target)[c/(8*sizeof(long))]|=1ul<<(c%(8*sizeof(long)));
        }
        return 0;
    }
    if(req==EVIOCGABS(ABS_X))((struct input_absinfo*)target)->value=snapshot_x;
    else if(req==EVIOCGABS(ABS_HAT0X))((struct input_absinfo*)target)->value=snapshot_hat;
    else return -1;
    return 0;
}
static void inject_axis(int fd,int code,int value) {
    struct input_event e[]={{.type=EV_ABS,.code=code,.value=value},
                            {.type=EV_SYN,.code=SYN_REPORT}};
    assert(write(fd,e,sizeof e)==sizeof e);
}
static void test_scripted_stick(void) {
    assert(!n_akeys && !n_ffkeys);
    assert(auto_add(frame_no,"FF",10) && auto_add(frame_no,"T150,110",10));
    assert(auto_on(20,NULL,NULL) && auto_on(21,NULL,NULL));
    assert(!auto_stick(0) && !auto_stick(1));
    assert(auto_add(frame_no,"SR",10) && auto_add(frame_no,"SU",10));
    assert(auto_stick(0)==32767 && auto_stick(1)==-32767);
    n_akeys=n_ffkeys=0;
    puts("PASS scripted touch and fast-forward never move the circle pad");
}
static void test_stick_pairs(void) {
    int fds[2][2];
    for(int k=0;k<2;k++) {
        assert(!pipe2(fds[k],O_NONBLOCK));
        pad_fd[k]=fds[k][0];
        for(int a=0;a<4;a++)st_rng[k][a]=(struct stick_axis){-1800,1800,0,-1600,1600};
    }
    n_pad=1;
    for(int calibrated=0;calibrated<=1;calibrated++) {
        st_calibrated[0]=calibrated;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++) {
            inject_axis(fds[0][1],ABS_X,dx*1600);
            inject_axis(fds[0][1],ABS_Y,dy*1600);
            game_input_poll();
            int full=dx && dy?23169:calibrated?32767:29126;
            assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==dx*full);
            assert(input_state(0,RETRO_DEVICE_ANALOG,0,1)==dy*full);
        }
    }
    puts("PASS all directions with and without left stick calibration");
    n_pad=2;
    // Only the second device changes Y. Keeping the last global X would
    // fabricate a diagonal that neither physical stick ever reported.
    inject_axis(fds[0][1],ABS_X,-1600);
    inject_axis(fds[0][1],ABS_Y,0);
    inject_axis(fds[1][1],ABS_Y,900);
    game_input_poll();
    assert(mapped.x==-32767 && mapped.y==0);
    assert(before_cal[0]==-29126 && before_cal[1]==0);
    onboard_pad=1;
    inject_axis(fds[1][1],ABS_Y,1800);
    game_input_poll();
    assert(mapped.x==0 && mapped.y==32767);
    onboard_pad=0;
    for(int dx=-1;dx<=1;dx+=2) {
        inject_axis(fds[0][1],ABS_X,dx*1600);
        inject_axis(fds[0][1],ABS_Y,0);
        // A second pad must not overwrite a held stick with another vector.
        inject_axis(fds[1][1],ABS_X,-dx*900);
        inject_axis(fds[1][1],ABS_Y,dx*900);
        inject_axis(fds[1][1],ABS_RX,1800);
        game_input_poll();
        assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==dx*32767);
        assert(!input_state(0,RETRO_DEVICE_ANALOG,0,1));
        assert(input_state(0,RETRO_DEVICE_ANALOG,1,0)==32767);
        inject_axis(fds[0][1],ABS_X,0);
        game_input_poll();
        assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==-dx*16383);
        assert(input_state(0,RETRO_DEVICE_ANALOG,0,1)==dx*16383);
        inject_axis(fds[1][1],ABS_X,0);
        inject_axis(fds[1][1],ABS_Y,0);
        inject_axis(fds[1][1],ABS_RX,0);
        game_input_poll();
        assert(!mapped.x && !mapped.y && !mapped.rx);
    }
    // A stronger diagonal on a second evdev source must not change the
    // direction of a deliberate horizontal movement on the handheld.
    map_controls.deadzone_pct=15;
    for(int builtin=0;builtin<2;builtin++) {
        onboard_pad=builtin;
        int other=1-builtin;
        for(int sign=-1;sign<=1;sign+=2) {
            inject_axis(fds[builtin][1],ABS_X,sign*1250);
            inject_axis(fds[builtin][1],ABS_Y,0);
            inject_axis(fds[other][1],ABS_X,-sign*1600);
            inject_axis(fds[other][1],ABS_Y,sign*1600);
            game_input_poll();
            assert(mapped.x==pad_axes[builtin][0] && mapped.x*sign>0 && !mapped.y);
            assert(before_cal[0]==pad_uncal[builtin][0] && !before_cal[1]);
            assert(builtin_priority_used && !builtin_priority_seen);
            diagnostic_enabled=1;diagnostic_axes(0);
            assert(builtin_priority_seen==1);
            diagnostic_enabled=0;builtin_priority_seen=0;
            memset(axes_seen,0,sizeof axes_seen);
            inject_axis(fds[builtin][1],ABS_X,sign*140);
            game_input_poll();
            assert(!builtin_priority_used && mapped.x*sign<0 && mapped.y*sign>0);
            inject_axis(fds[other][1],ABS_X,0);
            inject_axis(fds[other][1],ABS_Y,0);
            game_input_poll();
            assert(!mapped.x && !mapped.y);
        }
    }
    int forced;
    int16_t sample[2][4]={{1,0,12000,0},{32767,0,32767,0}};
    assert(stick_source(sample,2,0,0,0,&forced)==1 && !forced);
    sample[0][0]=10000;
    assert(stick_source(sample,2,0,0,35,&forced)==1 && !forced);
    sample[0][0]=12000;
    assert(stick_source(sample,2,0,0,35,&forced)==0 && forced);
    assert(stick_source(sample,2,2,0,15,&forced)==1 && !forced);
    map_controls.deadzone_pct=0;onboard_pad=0;
    for(int k=0;k<2;k++)inject_axis(fds[k][1],ABS_X,0);
    game_input_poll();
    puts("PASS built-in left stick, opposite stronger diagonal, both device orders and release");
    // A Plus can report a full RX/RY range and even nonzero samples.
    // Simulate initial values, later events, and the state-load snapshot.
    n_pad=1;
    board_type=STICK_SINGLE;
    set_pad_layout(0,PEEL_STICK_PAD);
    map_controls.right_disabled=disable_right_binding();
    assert(map_controls.right_disabled);
    struct retro_variable role={"citra_analog_function",NULL};
    int previous=n_opts;
    assert(!previous);
    strcpy(opts[0].k,role.key);strcpy(opts[0].v,"c_stick");n_opts=1;
    assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE,&role) && !strcmp(role.value,"touchscreen_pointer"));
    assert(!strcmp(opts[0].v,"c_stick"));
    sample_axis(0,2,-1800);sample_axis(0,3,1800);publish_sticks(1);
    assert(!stick[2] && !stick[3]);
    inject_axis(fds[0][1],ABS_RX,-1800);
    inject_axis(fds[0][1],ABS_RY,1800);
    inject_axis(fds[0][1],ABS_X,1600);
    tilt_event(fds[0][1],BTN_THUMBR,1);
    game_input_poll();
    assert(mapped.x==32767 && !mapped.rx && !mapped.ry && !(mapped.buttons&0x8000));
    map_controls.config.target[1]=MAP_CSTICK;
    refresh_stick_role();
    assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE,&role) && !strcmp(role.value,"c_stick"));
    assert(map_controls.right_disabled && !map_controls.pointer.enabled);
    t_down=1;
    for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
        inject_axis(fds[0][1],ABS_HAT0X,dx);
        inject_axis(fds[0][1],ABS_HAT0Y,dy);
        game_input_poll();
        int mag=dx && dy?23169:32767;
        assert(input_state(0,RETRO_DEVICE_ANALOG,0,0)==32767);
        assert(input_state(0,RETRO_DEVICE_ANALOG,1,0)==dx*mag);
        assert(input_state(0,RETRO_DEVICE_ANALOG,1,1)==dy*mag);
        assert(input_state(0,RETRO_DEVICE_POINTER,0,RETRO_DEVICE_ID_POINTER_PRESSED));
        assert(!(input_state(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK)&240));
    }
    inject_axis(fds[0][1],ABS_HAT0X,0);
    inject_axis(fds[0][1],ABS_HAT0Y,0);
    game_input_poll();
    assert(!mapped.rx && !mapped.ry);
    struct mapped_input neutral=map_sticks(&map_controls,240|256,0,0,0,32000,32000);
    assert(!neutral.rx && !neutral.ry && neutral.buttons==256);
    t_down=0;
    map_controls.config.target[1]=MAP_DPAD;
    refresh_stick_role();
    bool updated=false;
    assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && updated);
    assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && !updated);
    assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE,&role) && !strcmp(role.value,"touchscreen_pointer"));
    puts("PASS Plus D-pad C-Stick, eight directions, Circle Pad, touch, neutral and unbind");
    {
        // L2 as a modifier: A/B/X/Y move the C-Stick, everything else keeps working.
        struct map_state kept=map_controls;
        for(int row=MAP_L2_ROW;row<=MAP_R2_ROW;row++) {
            int key=1<<map_sources[row];
            map_controls=kept;map_controls.config.target[row]=MAP_CAMERA;
            refresh_stick_role();updated=false;
            assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && updated);
            assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE,&role) && !strcmp(role.value,"c_stick"));
            assert(map_controls.right_disabled && !map_controls.pointer.enabled);
            struct map_state *m=&map_controls;
            static const int face[4]={256,2,1,512}; // A right, Y left, B down, X up
            for(int set=0;set<16;set++) {
                int bits=0;
                for(int i=0;i<4;i++)if(set>>i&1)bits|=face[i];
                int cx=(set&1)-(set>>1&1),cy=(set>>2&1)-(set>>3&1),mag=cx && cy?23169:32767;
                struct mapped_input in=map_sticks(m,0,0,0,0,0,0);
                assert(!in.buttons && !in.rx && !in.ry && !m->camera);
                in=map_sticks(m,bits,0,0,0,0,0);
                assert(in.buttons==bits && !in.rx && !in.ry);           // no modifier, plain buttons
                in=map_sticks(m,key|bits|64|1024,30000,0,0,9000,9000);
                assert(in.rx==cx*mag && in.ry==cy*mag && in.x==30000);  // walk and turn together
                assert(in.buttons==(64|1024));                          // the modifier itself is not sent
                in=map_sticks(m,bits,0,0,0,0,0);
                assert(!in.buttons && !in.rx && !in.ry);                // still held after letting go of it
                in=map_sticks(m,0,0,0,0,0,0);
                in=map_sticks(m,bits,0,0,0,0,0);assert(in.buttons==bits);
            }
            // A remapped face button still counts by its physical place.
            m->config.target[2]=0;
            struct mapped_input in=map_sticks(m,key|256,0,0,0,0,0);assert(in.rx==32767 && !in.buttons);
            map_sticks(m,0,0,0,0,0,0);
            in=map_sticks(m,256,0,0,0,0,0);assert(in.buttons==1 && !in.rx);
            map_sticks(m,0,0,0,0,0,0);
            // The D-pad C-Stick can stay on at the same time, and rests while the face buttons turn.
            m->config.target[1]=MAP_CSTICK;
            in=map_sticks(m,key|64,0,0,0,0,0);assert(in.rx==-32767);
            in=map_sticks(m,key|64|256,0,0,0,0,0);assert(in.rx==32767);
            // Tilt owns its trigger and the left stick. The other trigger can turn the camera meanwhile.
            map_sticks(m,0,0,0,0,0,0);m->config.target[1]=MAP_DPAD;
            in=map_sticks(m,key|1,30000,0,key,0,0);assert(in.buttons==1 && !in.ry && !in.x);
            map_sticks(m,0,0,0,0,0,0);
            uint16_t other=key^MAP_R2_BIT^(1u<<12);
            in=map_sticks(m,key|other|1,30000,0,other,0,0);assert(!in.buttons && in.ry==32767 && !in.x);
            map_sticks(m,0,0,0,0,0,0);
            // Going back to the plain layout hands the right stick role back.
            map_controls=kept;refresh_stick_role();
            assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && updated);
        }
        map_controls=kept;map_controls.config.target[MAP_L2_ROW]=MAP_CAMERA;refresh_stick_role();
        env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated);
        tilt_event(fds[0][1],BTN_TL2,1);tilt_event(fds[0][1],BTN_EAST,1);
        t_down=1;game_input_poll();
        assert(input_state(0,RETRO_DEVICE_ANALOG,1,0)==32767 && !input_state(0,RETRO_DEVICE_ANALOG,1,1));
        assert(!(input_state(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK)&(256|4096)));
        assert(input_state(0,RETRO_DEVICE_POINTER,0,RETRO_DEVICE_ID_POINTER_PRESSED));
        tilt_event(fds[0][1],BTN_TL2,0);game_input_poll();
        assert(!input_state(0,RETRO_DEVICE_ANALOG,1,0));
        assert(!(input_state(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK)&256));
        tilt_event(fds[0][1],BTN_EAST,0);game_input_poll();
        tilt_event(fds[0][1],BTN_EAST,1);game_input_poll();
        assert(input_state(0,RETRO_DEVICE_JOYPAD,0,RETRO_DEVICE_ID_JOYPAD_MASK)&256);
        tilt_event(fds[0][1],BTN_EAST,0);game_input_poll();t_down=0;
        map_controls=kept;refresh_stick_role();
        assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE,&updated) && updated);
        puts("PASS L2/R2 + A/B/X/Y C-Stick, 16 combinations, walking, touch, early release, tilt and unbind");
    }
    snapshot_keys[0]=BTN_THUMBR;
    pad_snapshot(0);snapshot_keys[0]=0;
    assert(!(pad&0x8000) && !stick[2] && !stick[3]);
    t_down=1;
    assert(input_state(0,RETRO_DEVICE_POINTER,0,RETRO_DEVICE_ID_POINTER_PRESSED));
    t_down=0;
    assert(!input_state(0,RETRO_DEVICE_POINTER,0,RETRO_DEVICE_ID_POINTER_PRESSED));
    struct map_state swap=map_controls;swap.config.target[1]=MAP_RIGHT;
    struct mapped_input arrow=map_sticks(&swap,64|0x8000,0,0,0,20000,-20000);
    assert(arrow.buttons==64 && !arrow.rx && !arrow.ry);
    n_pad=2;
    set_pad_layout(1,"External");
    map_controls.right_disabled=disable_right_binding();
    assert(!map_controls.right_disabled);
    assert(env_cb(RETRO_ENVIRONMENT_GET_VARIABLE,&role) && !strcmp(role.value,"c_stick"));
    inject_axis(fds[0][1],ABS_RX,1800);inject_axis(fds[1][1],ABS_RY,900);
    game_input_poll();
    assert(!mapped.rx && mapped.ry==16383);
    board_type=STICK_DUAL;
    set_pad_layout(1,PEEL_STICK_PAD);
    assert(!block_right[1] && !disable_right_binding());
    right_off=1;set_pad_layout(1,"External");
    assert(block_right[1] && disable_right_binding());
    sample_axis(1,3,900);publish_sticks(2);game_input_poll();
    assert(!mapped.rx && !mapped.ry);
    right_off=0;board_type=STICK_UNKNOWN;block_right[0]=block_right[1]=0;
    n_opts=previous;
    puts("PASS Plus phantom axes, R3, touch release, external stick, RG DS and explicit Off");
    onboard_pad=-1;
    for(int k=0;k<2;k++) {
        close(fds[k][0]);close(fds[k][1]);
        memset(st_rng[k],0,sizeof st_rng[k]);
        st_calibrated[k]=0;
    }
    n_pad=0;
    puts("PASS independent paired stick samples across controllers and recenter");
}
static void test_pointer_release(void) {
    int joy[2],touch[2];
    assert(!pipe2(joy,O_NONBLOCK) && !pipe2(touch,O_NONBLOCK));
    pad_fd[0]=joy[0];n_pad=1;touch_fd=touch[0];
    for(int i=0;i<4;i++)st_rng[0][i]=(struct stick_axis){-1800,1800};
    struct map_state saved=map_controls;
    map_controls.deadzone_pct=15;map_controls.right_disabled=0;
    for(int both=0;both<2;both++) {
        pointer_role(&map_controls.pointer,both?"c_stick_and_touchscreen":"touchscreen_pointer",0,0);
        inject_axis(joy[1],ABS_RX,-400);inject_axis(joy[1],ABS_RY,400);
        inject_axis(joy[1],ABS_X,1400);
        tilt_event(joy[1],BTN_THUMBR,1);
        game_input_poll();
        assert(mapped.rx<0 && mapped.ry>0 && (mapped.buttons&0x8000));
        inject_axis(touch[1],ABS_MT_TRACKING_ID,12);
        game_input_poll();
        assert(input_state(0,RETRO_DEVICE_POINTER,0,RETRO_DEVICE_ID_POINTER_PRESSED));
        assert(mapped.x>0 && !mapped.rx && !mapped.ry && !(mapped.buttons&0x8000));
        inject_axis(touch[1],ABS_MT_TRACKING_ID,-1);
        for(int i=0;i<120;i++) {
            inject_axis(joy[1],ABS_RX,-400-(i%3)*5);
            game_input_poll();
            assert(!input_state(0,RETRO_DEVICE_POINTER,0,RETRO_DEVICE_ID_POINTER_PRESSED));
            assert(!mapped.rx && !mapped.ry && !(mapped.buttons&0x8000));
        }
        tilt_event(joy[1],BTN_THUMBR,0);
        inject_axis(joy[1],ABS_RX,900);game_input_poll();
        assert(mapped.rx>0);
        tilt_event(joy[1],BTN_THUMBR,1);game_input_poll();
        assert(mapped.buttons&0x8000);
        tilt_event(joy[1],BTN_THUMBR,0);
        inject_axis(touch[1],ABS_MT_TRACKING_ID,13);game_input_poll();
        inject_axis(touch[1],ABS_MT_TRACKING_ID,-1);
        inject_axis(joy[1],ABS_RX,0);inject_axis(joy[1],ABS_RY,0);game_input_poll();
        inject_axis(joy[1],ABS_RY,300);game_input_poll();
        assert(mapped.ry>0);
    }
    pointer_role(&map_controls.pointer,"c_stick",0,0);
    inject_axis(touch[1],ABS_MT_TRACKING_ID,14);game_input_poll();
    assert(mapped.ry>0 && t_down);
    inject_axis(touch[1],ABS_MT_TRACKING_ID,-1);
    inject_axis(joy[1],ABS_RY,0);inject_axis(joy[1],ABS_X,0);game_input_poll();
    assert(!strcmp(pointer_role(&map_controls.pointer,NULL,1,1),"off") && !map_controls.pointer.enabled);
    map_controls=saved;
    close(touch[0]);close(touch[1]);close(joy[0]);close(joy[1]);
    n_pad=0;touch_fd=-1;t_tap=0;pad_hit=0;
    memset(st_rng,0,sizeof st_rng);
    puts("PASS direct touch over residual pointer input, R3, recenter, new movement, Both and C-Stick");
}
static void test_pad_recovery(void) {
    int fds[2];
    assert(!pipe2(fds,O_NONBLOCK));
    pad_fd[0]=fds[0];n_pad=1;
    st_rng[0][0]=(struct stick_axis){-32767,32767};
    diagnostic_enabled=1;
    struct input_event axis={.type=EV_ABS,.code=ABS_X,.value=-30000};
    assert(write(fds[1],&axis,sizeof axis)==sizeof axis);
    game_input_poll();
    struct axis_example ex=axes_seen[0][0];
    assert(ex.dirty && ex.raw[0]==-30000 && ex.cal[0]==ex.out[0] && ex.out[1]==0);
    struct run_window window={0};
    struct panel_sampler sensors={0};
    diagnostic_sample(&window,10,0,60,0,&sensors,0);
    diagnostic_sample(&window,13,180,60,0,&sensors,0);
    diagnostic_sample(&window,14,240,60,1,&sensors,0);
    assert(window.fast && window.frame==240 && !axes_seen[0][0].dirty);
    diagnostic_enabled=0;
    stick[0]=before_cal[0]=0;
    puts("PASS evdev to calibrated and mapped axis, sample on fast-forward boundary");
    for(int shortcut=1;shortcut<=2;shortcut++) {
        int key=shortcut==1?BTN_TR:BTN_TL;
        tilt_event(fds[1],BTN_MODE,1);tilt_event(fds[1],key,1);
        assert(f_held && state_shortcut==shortcut);
        // No release events survive. Old commands in the queue must not replay.
        struct input_event stale={.type=EV_KEY,.code=BTN_START,.value=1};
        assert(write(fds[1],&stale,sizeof stale)==sizeof stale);
        snapshot_keys[0]=key;snapshot_keys[1]=BTN_DPAD_UP;
        pad_after_state(shortcut);
        game_input_poll();
        assert(!quit_req && !f_held && !state_shortcut && !menu_req && pad_raw()==16);
        tilt_event(fds[1],key,0);tilt_event(fds[1],BTN_DPAD_UP,0);
        snapshot_keys[0]=BTN_MODE;snapshot_keys[1]=key;
        pad_after_state(shortcut);
        assert(f_held && f_combo && !pad_raw());
        tilt_event(fds[1],BTN_MODE,0);tilt_event(fds[1],key,0);
        assert(!menu_req && !f_held && !state_shortcut);
    }
    tilt_event(fds[1],BTN_MODE,1);
    struct input_event drop[]={{.type=EV_SYN,.code=SYN_DROPPED},{.type=EV_KEY,.code=BTN_TR,.value=1}};
    assert(write(fds[1],drop,sizeof drop)==sizeof drop);
    input_poll();
    assert(pad_lost[0] && !state_shortcut);
    memset(snapshot_keys,0,sizeof snapshot_keys);
    snapshot_x=32767;snapshot_hat=-1;
    struct input_event report={.type=EV_SYN,.code=SYN_REPORT};
    assert(write(fds[1],&report,sizeof report)==sizeof report);
    input_poll();
    assert(!f_held && !menu_req && !pad_hit && !pad_lost[0] && stick[0]==32767 && hat_x==-1);
    snapshot_x=snapshot_hat=0;pad_after_state(0);
    struct input_event hat[]={{.type=EV_ABS,.code=ABS_HAT0X,.value=1},
        {.type=EV_ABS,.code=ABS_HAT0X,.value=0},{.type=EV_ABS,.code=ABS_HAT0X,.value=1}};
    assert(write(fds[1],hat,sizeof hat[0])==sizeof hat[0]);
    input_poll();
    resume_mask=pad_raw();
    assert(resume_mask==128);
    tilt_event(fds[1],BTN_EAST,1);
    assert(mapped.buttons==256);
    assert(write(fds[1],hat+1,2*sizeof hat[0])==2*sizeof hat[0]);
    game_input_poll();
    assert(mapped.buttons==(256|128) && !resume_mask);
    tilt_event(fds[1],BTN_EAST,0);
    pad_after_state(0);
    tilt_event(fds[1],BTN_MODE,1);tilt_event(fds[1],BTN_MODE,0);
    assert(menu_req && !f_held && !state_shortcut && !pad_raw());
    menu_req=0;st_rng[0][0]=(struct stick_axis){0};
    close(fds[0]);close(fds[1]);n_pad=0;
    puts("PASS both state shortcuts, missing F release, held F, queued actions and split SYN_DROPPED");
}

static void test_session(void) {
    assert(!capture_state_key(BTN_TR,1));
    f_held=1; pause_active=1;
    assert(!capture_state_key(BTN_TL,1));
    pause_active=0;
    assert(!capture_state_key(BTN_TR2,1));
    assert(capture_state_key(BTN_TR,1) && state_shortcut==1 && f_combo);
    assert(capture_state_key(BTN_TL,1) && state_shortcut==1);
    state_shortcut=0;
    assert(capture_state_key(BTN_TL,1) && state_shortcut==2);
    assert(!(pad_raw()&((1<<10)|(1<<11))));
    state_shortcut=f_held=f_combo=0;
    puts("PASS F + R1 save, F + L1 load and pause isolation");
    bool reply=true;
    assert(env_cb(RETRO_ENVIRONMENT_GET_FASTFORWARDING,&reply) && !reply);
    ff_active=1;
    assert(env_cb(RETRO_ENVIRONMENT_GET_FASTFORWARDING,&reply) && reply);
    ff_active=0;
    assert(ff_choice(NULL)==1 && ff_choice("invalid")==1);
    struct ff_clock clock={0};
    for (int i=0;i<4;++i) {
        int hz=(int[]){90,120,180,240}[i];
        assert(ff_choice(ff_caps[i])==i);
        double t=100;
        for (int frame=0;frame<60*hz;++frame) {
            double deadline=ff_deadline(&clock,i,60,t,t+0.002);
            assert(deadline>t && deadline-t<0.012);
            t=deadline+0.0001;
        }
        assert(t>160 && t<160.001);
        assert(!ff_deadline(&clock,i,60,t,t+0.8));
        assert(ff_deadline(&clock,i,60,t+1,t+1)>t+1);
    }
    // A game that draws every other frame: heavy frames of 1.6 steps, light ones of 0.2. The
    // light ones make up the debt, so 120 frames take what the limit allows (#27).
    for (int i=0;i<4;++i) {
        static const double factor[]={1.5,2,3,4};
        double step=1.0/(60*factor[i]),t=500+i*100,start=t;
        clock.deadline=0;
        for (int frame=0;frame<120;++frame) {
            double end=t+(frame%2?0.2:1.6)*step;
            double deadline=ff_deadline(&clock,i,60,t,end);
            t=deadline?deadline:end;
        }
        assert(t-start<120*step*1.02 && t-start>120*step*0.98);
    }
    assert(!ff_deadline(&clock,4,60,0,0) && !clock.deadline);
    assert(!ff_deadline(&clock,1,0,0,0));
    struct overlay_temps both={100,150};
    struct overlay_text label=overlay_glyphs(120,200,both,0,0);
    assert(label.count==34 && label.glyph[0]==022222);
    for (int compact=0;compact<3;++compact) {
        struct overlay_text scaled=overlay_glyphs(999,999,both,15,compact);
        assert(scaled.count==(compact==2?37:compact?42:48));
        assert(scaled.glyph[scaled.cpu_at]==074447 && scaled.glyph[scaled.gpu_at]==034557);
        hud_detail(&scaled,&(struct hud_stats){.ram=999,.last_peak=999,.hint=072222});
        assert(scaled.count==(compact==2?50:compact?55:61) && scaled.count<=OVERLAY_CAPACITY);
        assert(compact!=2 || (4*scaled.count+34+4)<=240);
    }
    struct overlay_text detail=label;
    struct hud_stats sample={.ram=913,.last_peak=150,.hint=hud_hint(0,20000,0,0)};
    hud_detail(&detail,&sample);
    assert(detail.count>label.count && detail.count<=OVERLAY_CAPACITY && sample.hint==074717);
    assert(hud_hint(0,0,16000,0)==034557 && hud_hint(0,0,0,0.91)==074447);
    assert(hud_hint(0,0,0,0)==0 && hud_hint(1,0,0,0)==072222);
    assert(label.cpu_at==15 && label.gpu_at==25);
    assert(label.glyph[label.cpu_at]==074447 && label.glyph[label.gpu_at]==034557);
    label=overlay_glyphs(60,100,(struct overlay_temps){-1,-1},0,0);
    assert(label.count==13 && label.cpu_at<0 && label.gpu_at<0);
    label=overlay_glyphs(60,100,(struct overlay_temps){-1,47},0,0);
    assert(label.count==22 && label.cpu_at<0 && label.gpu_at==14);
    label=overlay_glyphs(60,100,(struct overlay_temps){42,-1},0,0);
    assert(label.count==22 && label.cpu_at==14 && label.gpu_at<0);
    struct thermal_reader reader={0};
    mkdir("thermal_zone0",0700); mkdir("thermal_zone1",0700);
    const char *sensor_paths[]={"thermal_zone0/type","thermal_zone1/type","thermal_zone0/temp","thermal_zone1/temp","thermal_zone0/temp"};
    const char *sensor_values[]={"gpu-thermal","cpu-thermal","41900","53500","not-ready"};
    for (int i=0;i<5;i++) {
        FILE *out=fopen(sensor_paths[i],"w");assert(out);
        fputs(sensor_values[i],out);fclose(out);
        if (i==3 || i==4) {
            struct overlay_temps t=overlay_temperatures(&reader,".",1.0+(i-3)*0.9);
            assert(t.gpu==42 && t.cpu==54);
        }
    }
    struct overlay_temps t=overlay_temperatures(&reader,".",2.0);
    assert(t.cpu==54 && t.gpu==-1);
    char reading[32];
    pm_temperature(reading,sizeof reading,"CPU",t.cpu);assert(!strcmp(reading,"CPU  54°C"));
    pm_temperature(reading,sizeof reading,"GPU",t.gpu);assert(!strcmp(reading,"GPU  —"));
    assert(temperature_read("missing.temp")==-1);
    FILE* f=fopen("temp.test","w"); assert(f); fputs("64700\n",f); fclose(f);
    assert(temperature_read("temp.test")==65);
    f=fopen("temp.test","w"); assert(f); fputs("9999999",f); fclose(f);
    assert(temperature_read("temp.test")==-1);
    puts("PASS fast-forward latch, 60 simulated seconds per limit, bounded catch-up, temperature and FPS glyphs");
}

static int quick_captures;
static void capture_stub(int x,int y,int w,int h,unsigned format,unsigned type,void* data) {
    ++quick_captures;
    memset(data,0x55,(size_t)w*h*4);
}
static int state_stub(const char* dir,const char* rom,int load) {
    struct slot_info q;
    assert(!load && !strcmp(rom,game_path) && slot_quick_info(&q,&slots,meter.scale_mode));
    assert(!strcmp(dir,q.dir));mkdir(dir,0755);
    FILE *f=fopen(q.path,"wb");assert(f);fputs("state",f);fclose(f);return 0;
}
static int failed_state_stub(const char* dir,const char* rom,int load) {
    return 4;
}
static void test_memory_sample(void) {
    FILE *previous=logf_;
    int diagnostics=diagnostic_enabled, vk=vk_direct;
    logf_=tmpfile();assert(logf_);
    unsetenv("PEEL_MEMORY_TRACE");
    diagnostic_enabled=1;
    memory_sample("off");
    setenv("PEEL_MEMORY_TRACE","1",1);
    diagnostic_enabled=0;
    memory_sample("disabled");
    assert(ftell(logf_)==0);
    diagnostic_enabled=1;
    vk_direct=0;memory_sample("loaded");
    vk_direct=1;memory_sample("play");
    rewind(logf_);
    char line[256];
    for(int i=0;i<2;i++) {
        assert(fgets(line,sizeof line,logf_));
        assert(strstr(line,i?"phase=play renderer=vulkan":"phase=loaded renderer=opengl"));
        long rss,peak,available;
        char *fields=strstr(line,"rss_kib=");
        assert(fields && sscanf(fields,"rss_kib=%ld peak_kib=%ld available_kib=%ld",&rss,&peak,&available)==3);
        assert(rss>=0 && peak>=0 && available>=0);
    }
    assert(!fgets(line,sizeof line,logf_));
    fclose(logf_);logf_=previous;
    unsetenv("PEEL_MEMORY_TRACE");
    diagnostic_enabled=diagnostics;vk_direct=vk;
    puts("PASS memory trace opt-in, diagnostic override and renderer labels");
}
static void test_sleep_save(void) {
    struct sleep_save_status s={.enabled=1,.ready=1};
    assert(!strcmp(sleep_save_skip(0,s),"memory-unknown"));
    assert(!strcmp(sleep_save_skip(70*1024-1,s),"low-memory"));
    for (int mib=70;mib<=88;++mib) assert(!sleep_save_skip(mib*1024,s));
    assert(!sleep_save_skip(192*1024,s));
    s.preserve=1;
    assert(!strcmp(sleep_save_skip(76*1024,s),"preserve-previous"));
    s.preserve=0;
    s.keyboard=1;
    assert(!strcmp(sleep_save_skip(76*1024,s),"keyboard"));
    s.keyboard=0;
    s.restoring=1;
    assert(!strcmp(sleep_save_skip(76*1024,s),"restore-pending"));
    s.restoring=0;
    s.ready=0;
    assert(!strcmp(sleep_save_skip(76*1024,s),"not-ready"));
    s.enabled=0;
    assert(!strcmp(sleep_save_skip(76*1024,s),"disabled"));
    puts("PASS sleep shutdown memory bounds and protected sessions");
}
static void test_quick_save(void) {
    game_path="Quick.3dsx";FILE *f=fopen(game_path,"wb");assert(f);fputs("sample",f);fclose(f);
    FW=400;FH=480;glBindFramebuffer=fake_bind;glReadPixels=capture_stub;b_front=0;
    assert(quick_save(NULL,RESCUE_MIN)==6);
    for(unsigned i=0;i<3;i++) {
        meter.scale_mode=i;assert(!quick_save(state_stub,RESCUE_MIN));
        struct slot_info q;assert(slot_quick_info(&q,&slots,i));
        assert(q.bytes==5 && slot_picture_read(&q,&saved_picture) && saved_picture.mode==i);
        int captures=quick_captures;
        assert(quick_save(failed_state_stub,SLEEP_SAVE_MIN)==4);
        assert(slot_picture_read(&q,&saved_picture) && saved_picture.mode==i);
        assert(!quick_save(state_stub,RESCUE_MIN-1));
        assert(quick_captures==captures && slot_quick_info(&q,&slots,i) && q.bytes==5);
        char thumb[320];snprintf(thumb,sizeof thumb,"%s.thumb",q.path);
        assert(access(thumb,F_OK)==-1 && errno==ENOENT);
        assert(!quick_save(state_stub,RESCUE_MIN) && quick_captures==captures+1);
        assert(slots.latest==-1 && !undo_info.bytes);
    }
    // Quick resume without a readable preview: the same check as the
    // PEEL_QUICK_LOAD path in peel.c must accept it (the folder carries
    // the mode), while a preview for another mode is still rejected.
    #define QUICK_REJECTED(q) (!slot_quick_info(&(q),&slots,meter.scale_mode) || !(q).bytes || \
        (slot_picture_read(&(q),&saved_picture) && saved_picture.mode!=meter.scale_mode))
    for(unsigned i=0;i<3;i++) {
        meter.scale_mode=i;struct slot_info q;
        assert(!QUICK_REJECTED(q));
        char thumb[320];snprintf(thumb,sizeof thumb,"%s.thumb",q.path);
        struct slot_picture other=saved_picture;other.mode=(i+1)%3;
        f=fopen(thumb,"r+b");assert(f);
        fseek(f,(long)offsetof(struct slot_picture,mode),SEEK_SET);
        assert(fwrite(&other.mode,sizeof other.mode,1,f)==1);fclose(f);
        assert(slot_picture_read(&q,&saved_picture) && QUICK_REJECTED(q));
        assert(!unlink(thumb) && !QUICK_REJECTED(q));
        unlink(q.path);assert(QUICK_REJECTED(q));
    }
    #undef QUICK_REJECTED
    b_front=-1;meter.scale_mode=0;game_path=NULL;
    puts("PASS quick save with and without readback, failed overwrite and all three scale modes");
}
static void test_save_status(void) {
    game_path="Status.3dsx";FILE *f=fopen(game_path,"wb");assert(f);fputs("status",f);fclose(f);
    refresh_slots();assert(slots_ready);
    struct save_status s;
    assert(!save_status_take(&s));
    // Completed saves leave nothing to report.
    save_status_begin(0);save_status_end(0);assert(!save_status_take(&s));
    // Cut short by a watchdog, the memory guard or a power cut.
    save_status_begin(0);
    assert(save_status_take(&s) && s.state=='b' && !save_status_take(&s));
    save_status_begin(0);save_status_end(4);
    assert(save_status_take(&s) && s.state=='f' && s.code==4);
    // A power-off after sleep that the card was too slow for.
    save_status_begin(1);assert(save_status_take(&s) && s.state=='b' && s.code==SAVE_SLEEP_SLOW);
    save_status_begin(1);save_status_end(0);assert(!save_status_take(&s));
    char path[320];assert(save_status_path(path,sizeof path,0));
    f=fopen(path,"w");assert(f);fputs("2 x",f);fclose(f);
    assert(!save_status_take(&s) && access(path,F_OK));
    const struct save_status all[]={{'b',0},{'f',4},{'f',6},{'f',SAVE_SKIP_MEMORY},{'f',SAVE_SKIP_OTHER},
        {'b',SAVE_SLEEP_SLOW},{'f',SAVE_SLEEP_SLOW}};
    for(int i=0;i<7;i++)for(int lang=0;lang<4;lang++) {
        const char *text=save_status_text(all[i],lang);
        assert(*text && strlen(text)<127);
        for(int other=0;other<lang;other++)assert(strcmp(text,save_status_text(all[i],other)));
    }
    char text[96];
    save_status_latest(text,sizeof text,0);assert(!strcmp(text,"No auto-save to load"));
    struct slot_info older,newer;
    assert(slot_rescue_info(&older,&slots,1) && slot_quick_info(&newer,&slots,2));
    mkdir(older.dir,0755);mkdir(newer.dir,0755);
    f=fopen(older.path,"w");assert(f);fputs("a",f);fclose(f);
    f=fopen(newer.path,"w");assert(f);fputs("b",f);fclose(f);
    struct timespec t1[2]={{1000000000,0},{1000000000,0}},t2[2]={{1700000000,0},{1700000000,0}};
    assert(!utimensat(AT_FDCWD,older.path,t1,0) && !utimensat(AT_FDCWD,newer.path,t2,0));
    assert(slot_quick_info(&newer,&slots,2));
    save_status_latest(text,sizeof text,1);
    assert(strstr(text,"가장 최근 자동 저장") && strstr(text,newer.date));
    unlink(older.path);unlink(newer.path);unlink(game_path);
    slots_ready=0;game_path=NULL;
    puts("PASS automatic save record, interruption, four languages and newest state");
}
static int begin_calls;
static int begin_stub(const char *dir,const char *rom) { ++begin_calls; return strcmp(rom,game_path)?6:0; }
static void test_rescue_begin(void) {
    struct slot_info target={0};
    game_path="Begin.3dsx";
    snprintf(target.dir,sizeof target.dir,"begin-test");
    int rc=rescue_write(failed_state_stub,begin_stub,&target);
    // The host can be short of memory or space. Neither may reach the core.
    assert(rc==0 ? begin_calls==1 : begin_calls==0 && (rc==4 || rc==SLOT_BUSY));
    if(!rc)assert(rescue_write(failed_state_stub,NULL,&target)==4 && begin_calls==1);
    rmdir(target.dir);game_path=NULL;
    puts("PASS emergency state capture with a background commit and the synchronous fallback");
}
static void sustained_pressure(struct rescue_watch *w,double start) {
    for(int i=0;i<6;++i)assert(!rescue_pressure(w,RESCUE_LOW,0,start+0.5*i,60+i*0.5));
    assert(rescue_pressure(w,RESCUE_MIN,0,start+3,63));
}
static void test_rescue_pressure(void) {
    struct rescue_watch w={0};
    // A long startup or pause does not advance the first minute of play.
    for(int i=0;i<120;++i)assert(!rescue_pressure(&w,100*1024,0,500+i*0.5,i*0.5));
    sustained_pressure(&w,560);
    long invalid[]={0,RESCUE_MIN-1,RESCUE_LOW+1,192*1024};
    for(unsigned i=0;i<sizeof invalid/sizeof invalid[0];++i) {
        w=(struct rescue_watch){0};
        for(int j=0;j<6;++j)assert(!rescue_pressure(&w,RESCUE_LOW,0,60+0.5*j,60+0.5*j));
        assert(!rescue_pressure(&w,invalid[i],0,63,63));
        sustained_pressure(&w,63.5);
    }
    w=(struct rescue_watch){0};
    assert(!rescue_pressure(&w,RESCUE_MIN,0,60,60));
    sustained_pressure(&w,80); // missed samples
    for(int i=0;i<2;++i) {
        rescue_result(&w,SLOT_BUSY,84+i*4);
        assert(w.retries==i+1);
        sustained_pressure(&w,84.5+i*4);
    }
    rescue_result(&w,SLOT_BUSY,92);
    assert(!w.retries && w.next==992);
    assert(!rescue_pressure(&w,RESCUE_LOW,0,991.5,991.5));
    sustained_pressure(&w,992);
    rescue_result(&w,4,1000);
    assert(w.next==1900);

    // Two hours under constant pressure. Check the rolling cap across
    // hour boundaries, with four seconds spent on each write.
    w=(struct rescue_watch){0};
    const int expected[]={63,970,1877,3670,4577,5484};
    unsigned count=0;
    for(int half=0;half<2*7200;++half) {
        double t=half*0.5;
        if(!rescue_pressure(&w,100*1024,0,t,t))continue;
        assert(count<sizeof expected/sizeof expected[0] && t==expected[count]);
        count++;
        rescue_result(&w,0,t+4);
    }
    assert(count==6);
    // A free graphics reserve does not count, and never lowers the minimum for a save.
    w=(struct rescue_watch){0};
    for(int i=0;i<6;++i)assert(!rescue_pressure(&w,182*1024,70*1024,60+0.5*i,60+0.5*i));
    assert(rescue_pressure(&w,182*1024,70*1024,63,63));
    w=(struct rescue_watch){0};
    for(int i=0;i<20;++i) {
        assert(!rescue_pressure(&w,183*1024,70*1024,60+0.5*i,60+0.5*i));
    }
    for(int i=20;i<40;++i)assert(!rescue_pressure(&w,RESCUE_MIN-1,70*1024,60+0.5*i,60+0.5*i));
    const char *info[]={"MemTotal: 9 kB\nMemAvailable:  187392 kB\nCmaTotal: 262144 kB\nCmaFree:  71680 kB\n",
                        "MemAvailable:  187392 kB\nDirty: 3 kB\n"};
    for(int i=0;i<2;++i) {
        FILE *f=fmemopen((void*)info[i],strlen(info[i]),"r");
        long reserve=-1;
        assert(f && rescue_meminfo(f,&reserve)==187392 && reserve==(i?0:71680));
        fclose(f);
    }
    puts("PASS emergency warmup, sustained pressure, bounded retries and rolling hourly limit");
}
static long long storm_text(const char *text) {
    FILE *f=fmemopen((void*)text,strlen(text),"r");
    assert(f);
    long long n=storm_count(f);
    fclose(f);
    return n;
}
static int fence_late,fence_pipe[2];
static void fence_note(int step) {
    fence_late=step;
    if(step==2) assert(write(fence_pipe[1],"x",1)==1);
}
static void test_fence(void) {
    struct fence_wait w;
    assert(!pipe(fence_pipe));
    assert(!fence_wait(fence_pipe[0],1,1,fence_note,&w) && fence_late==1 && w.result==0 && w.steps==1);
    assert(fence_wait(fence_pipe[0],1,4,fence_note,&w) && fence_late==2 && w.steps==2);
    fence_late=0;
    assert(fence_wait(fence_pipe[0],1,4,fence_note,&w) && !fence_late && !w.steps);
    close(fence_pipe[1]);
    assert(!fence_wait(fence_pipe[0],1,4,fence_note,&w) && !fence_late && w.result==1);   // hung up
    close(fence_pipe[0]);
    assert(!fence_wait(fence_pipe[0],1,4,fence_note,&w) && (w.revents&POLLNVAL));
    puts("PASS a late GPU fence is reported and waited for, a broken one fails at once");
}
// A display that accepts every commit. This host has no .vop interrupt line,
// so the picture is calm as soon as the border is off.
static int plane_commits;
drmModeAtomicReq *drmModeAtomicAlloc(void) { return malloc(1); }
void drmModeAtomicFree(drmModeAtomicReq *r) { free(r); }
int drmModeAtomicCommit(int fd,drmModeAtomicReq *r,uint32_t flags,void *data) { plane_commits++; return 0; }
drmModePlaneRes *drmModeGetPlaneResources(int fd) { return NULL; }
void drmModeFreePlaneResources(drmModePlaneRes *r) {}
drmModePlane *drmModeGetPlane(int fd,uint32_t id) { return NULL; }
void drmModeFreePlane(drmModePlane *p) {}
drmModeObjectProperties *drmModeObjectGetProperties(int fd,uint32_t id,uint32_t type) { return NULL; }
void drmModeFreeObjectProperties(drmModeObjectProperties *p) {}
drmModePropertyRes *drmModeGetProperty(int fd,uint32_t id) { return NULL; }
void drmModeFreeProperty(drmModePropertyRes *p) {}
// Referenced by the same functions, not reached here.
drmModeAtomicReq *drmModeAtomicDuplicate(drmModeAtomicReqPtr r) { return NULL; }
int drmModeAddFB2(int fd,uint32_t w,uint32_t h,uint32_t format,const uint32_t handles[4],
                  const uint32_t pitches[4],const uint32_t offsets[4],uint32_t *fb,uint32_t flags) { return -1; }
int drmModeRmFB(int fd,uint32_t fb) { return 0; }
int drmIoctl(int fd,unsigned long request,void *arg) { return -1; }

static void test_storm_border(void) {
    const struct screen old[2]={scr[0],scr[1]};
    const int rects=need_rects;
    plane_bad_n=0;
    unlink(STORM_FILE);
    scr[0]=(struct screen){.plane=57,.p_fb=1,.p_crtc=1,.p_sx=2,.p_sy=3,.p_sw=4,.p_sh=5,
        .p_cx=6,.p_cy=7,.p_cw=8,.p_ch=9,.p_rot=10,.rot_0=1};
    border_live[0]=(struct border_plane){.id=71,.prop={1,1}};
    border_live[1]=(struct border_plane){.id=85,.prop={1,1}};
    assert(storm_other_plane(0,STORM_RATE)==1 && plane_commits==1);
    assert(!border_live[0].id && !border_live[1].id && scr[0].plane==57);
    // The next game keeps its upper plane and leaves the border's two alone.
    plane_bad_n=0;
    storm_recall();
    assert(scr[0].plane==57 && plane_bad_n==2 && plane_is_bad(71) && plane_is_bad(85));
    // A lone counter strip is added to the note.
    border_live[0]=(struct border_plane){.id=99,.prop={1,1}};
    assert(storm_other_plane(0,STORM_RATE)==1);
    plane_bad_n=0;
    storm_recall();
    assert(plane_bad_n==3 && plane_is_bad(71) && plane_is_bad(85) && plane_is_bad(99));
    unlink(STORM_FILE);
    plane_bad_n=0;
    scr[0]=old[0]; scr[1]=old[1]; need_rects=rects;
    puts("PASS border planes that stormed are avoided by the next game");
}
static void test_storm(void) {
    const char *head="            CPU0       CPU1       CPU2       CPU3\n"
                     " 27:        900          0          0          0  GICv3 1 Level     ttyS2\n";
    char text[512];
    snprintf(text,sizeof text,"%s 30:  599054097          1          2          0  GICv3              180 Level     fe043e00.iommu, fe040000.vop\n",head);
    assert(storm_text(text)==599054100);
    assert(storm_text(head)==-1);

    struct storm_watch w={0};
    long long n=1000;
    double t=10;
    // Two panels at 60 Hz, then one short burst.
    for(int i=0;i<100;i++,t+=STORM_PERIOD,n+=120*STORM_PERIOD)assert(!storm_sample(&w,n,t,STORM_RATE));
    assert(w.next==t);
    n+=157330*STORM_PERIOD; assert(!storm_sample(&w,n,t,STORM_RATE)); t+=STORM_PERIOD;
    n+=120*STORM_PERIOD; assert(!storm_sample(&w,n,t,STORM_RATE) && !w.high); t+=STORM_PERIOD;
    // A pause during a storm needs a fresh measurement.
    n+=157330*STORM_PERIOD; assert(!storm_sample(&w,n,t,STORM_RATE)); t+=60;
    n+=157330*60; assert(!storm_sample(&w,n,t,STORM_RATE) && !w.high);
    // The restarts are bounded even when the storm never stops.
    int restarts=0;
    for(int i=0;i<200;i++) {
        t+=STORM_PERIOD; n+=157330*STORM_PERIOD;
        long long rate=storm_sample(&w,n,t,STORM_RATE);
        if(rate) { assert(rate==157330); restarts++; storm_done(&w); }
    }
    assert(restarts==STORM_LIMIT);
    // No display line on this kernel, and a counter that went backwards.
    w=(struct storm_watch){0};
    for(int i=0;i<5;i++)assert(!storm_sample(&w,-1,10+STORM_PERIOD*i,STORM_RATE));
    w=(struct storm_watch){0};
    assert(!storm_sample(&w,1000000000,10,STORM_RATE));
    assert(!storm_sample(&w,5,10+STORM_PERIOD,STORM_RATE) && !w.high);
    puts("PASS display interrupt storm rate, pauses and bounded restarts");

    // The planes noted for the next game.
    static const struct { const char *text; int ok,bad; } notes[]={
        {"53 47 41",1,2},{"53",0,0},{"",0,0},{"x",0,0},{"0 41",0,0},{"41 41",0,1}};
    for(unsigned i=0;i<sizeof notes/sizeof *notes;i++) {
        uint32_t use=0;
        plane_bad_n=0;
        FILE *f=fmemopen((void*)(notes[i].text[0]?notes[i].text:" "),strlen(notes[i].text)+!notes[i].text[0],"r");
        assert(f);
        assert(storm_list(f,&use)==notes[i].ok && plane_bad_n==notes[i].bad);
        fclose(f);
        if(notes[i].ok) assert(use==53 && plane_is_bad(41) && plane_is_bad(47) && !plane_is_bad(53));
    }
    for(uint32_t i=1;i<20;i++) plane_mark_bad(i);
    assert(plane_bad_n==8);
    plane_bad_n=0;
    puts("PASS planes that stormed are noted, a damaged note is ignored");
}
static void test_timing(void) {
    // Drive the same KMS callback used by the presenter, including both CRTCs.
    scr[0].crtc=5; scr[1].crtc=6;
    shown_frame=1;
    on_flip(0,1,1,0,6,NULL);
    struct display_meter dual={0};
    meter_bottom(&dual,11000,1);meter_bottom(&dual,11200,1);
    meter_bottom(&dual,120000,2);
    assert(dual.panels.held==109000 && dual.panels.gaps==1);
    meter_input(&dual,100000,3);meter_flip(&dual,110000,2,0);
    meter_flip(&dual,122000,3,0);
    assert(dual.panels.inputs==1 && dual.panels.lag_us==22000);
    meter_input(&dual,125000,4);meter_break(&dual);
    meter_bottom(&dual,9000000,4);meter_flip(&dual,9000000,4,0);
    assert(dual.panels.inputs==1 && dual.panels.gaps==1);
    struct render_sample_v1 start={sizeof start,1,2000,10,0},end={sizeof end,1,4500,17,1};
    panel_render_delta(&dual.panels,&start,&end);
    assert(dual.panels.wait_us==2500 && dual.panels.scaled==7 && dual.panels.defects);
    panel_render_delta(&dual.panels,&end,&start);
    assert(dual.panels.render_samples==1);
    meter_arm(&dual);
    meter_bottom(&dual,10000000,5);meter_flip(&dual,10000000,5,0);
    meter_flip(&dual,190000000,6,0);meter_bottom(&dual,190000010,6);
    assert(dual.phase==TR_DONE && dual.test_panels.gaps==1);
    meter_bottom(&dual,190030000,7);assert(dual.test_panels.gaps==1);
    panel_temperature(&dual.panels,66,73);panel_temperature(&dual.panels,-1,63);
    assert(dual.panels.cpu_plus_one==67 && dual.panels.gpu_plus_one==74);
    assert(!meter.frame);
    on_flip(0,1,1,0,5,NULL);
    on_flip(0,2,1,20000,5,NULL);
    shown_frame=3;
    on_flip(0,3,1,99999,5,NULL);
    shown_frame=4;
    on_flip(0,4,1,199999,5,NULL);
    assert(meter.run.gaps==2 && meter.run.held==100000 && meter.run.holds==1);
    assert(meter.run.worst==100000 && meter.run.frames==3);
    meter_break(&meter);
    meter_arm(&meter);
    meter_flip(&meter,99000000,5,0);
    meter_flip(&meter,99020000,6,0);
    meter_break(&meter);
    assert(meter.phase==TR_INTERRUPTED && meter.run.us==219999);
    meter_arm(&meter);
    for (int i=0;i<=9001;++i) meter_flip(&meter,100000000+i*20000,7+i,0);
    assert(meter.phase==TR_DONE && meter.trial.us==TRIAL_US && meter.trial.held==0);
    meter_flip(&meter,9,9010,0);
    assert(meter.invalid);
    memset(&meter,0,sizeof meter);
    FILE* f=tmpfile(); assert(f);
    fputs("peel-gl mode=2 waits=5 blocked_us=384502 max_us=4 skipped_draws=0 ahead=9\n",f);
    fflush(f);
    struct shader_report r=shader_tail(fileno(f));
    assert(r.blocked==384502 && r.skipped==0);
    assert(shader_tail(-1).blocked==-1 && report_number(" blocked_us=7x"," blocked_us=")==-1);
    fclose(f);
    puts("PASS upper KMS timing, duplicate, pause, trial boundary, clock reset and shader report");
}

static void test_menu_icons(void) {
    // Explicit layout expectations keep a reordered setting from silently inheriting its neighbour.
    static const int ids[][9]={{0},{0,1,4,31},{32,33,34,35,36},{18,19,20,21,22,23},
        {13,14,15,16,17},{24,25,26,27,28,29,30,31},{2,5,6,9,26,DISPLAY_VERT},{3,7,8,DISPLAY_LOOKAHEAD,10},{24,25,27,28,29,30},{DISPLAY_SCALING,DISPLAY_LATENCY,DISPLAY_VK_DRIVER,DISPLAY_SLIDER,DISPLAY_TIMING}};
    static const int count[]={M_N+1,6,6,7,6,GFX_ROWS,6,5,6,5};
    assert(pm_row_y(M_N,M_QUIT)+pm_row_h(M_N,M_QUIT)<PM_FOOT_Y);
    // With achievements there is one row more, below Display & tools. Every row keeps its number.
    assert(M_ACH==PAUSE_ACH && card_tools_row(PAGE_PAUSE,M_ACH));
    for(int n=M_N;n<=M_N+1;n++) {
        for(int i=0,row=0;i<n;i++) {
            assert(pause_slot(PAGE_PAUSE,n,pause_row(PAGE_PAUSE,n,i))==i && row==pause_row(PAGE_PAUSE,n,i));
            int side,next=pause_step(PAGE_PAUSE,n,row,1),y=card_row_y(PAGE_PAUSE,n,row),h=card_row_h(PAGE_PAUSE,n,row);
            assert(pause_step(PAGE_PAUSE,n,next,-1)==row && card_hit(PAGE_PAUSE,100,y+h/2,n,&side)==row);
            assert(i==n-1?next==M_RESUME && y+h<PM_FOOT_Y:y+h<card_row_y(PAGE_PAUSE,n,next));
            row=next;
        }
    }
    assert(pause_step(PAGE_PAUSE,M_N+1,M_BRIGHT,1)==M_ACH && pause_step(PAGE_PAUSE,M_N+1,M_ACH,1)==M_FIT);
    assert(pause_step(PAGE_PAUSE,M_N,M_BRIGHT,1)==M_FIT && pause_step(PAGE_QUICK,M_N+1,2,1)==3);
    assert(display_advanced_count()==4 && card_fallback()==PAGE_GRAPHICS);
    for(int n=1;n<=6;n++)
        assert(card_row_y(PAGE_DETAIL,n,n-1)+card_row_h(PAGE_DETAIL,n,n-1)<=360);
    for(int p=0;p<PAGE_DETAIL+display_advanced_count();p++) {
        for(int i=0;i<count[p];i++) {
            int mark=card_mark(p,i);
            assert(mark>=0 && mark<MARK_COUNT);
            for(int j=0;j<i;j++)assert(mark!=card_mark(p,j));
            if(p==PAGE_SYSTEM && i==5)assert(mark==MARK_AUDIO);
            else if(p==PAGE_INPUT && i==6)assert(mark==MARK_MAPPING);
            else if(p==PAGE_QUICK && i>=4)assert(mark==(i==4?MARK_AUTO:MARK_ADVICE));
            else if(p==PAGE_VIDEO && i==5)assert(mark==MARK_SLIDERS);
            else if(p && !(p==PAGE_GRAPHICS && i==GFX_BACK))
                assert(mark==peel_setting_marks[ids[p][i]]);
        }
        assert(card_mark(p,-1)==-1 && card_mark(p,count[p])==-1);
    }
    assert(card_tools_row(PAGE_PAUSE,M_BRIGHT) && card_mark(PAGE_PAUSE,M_BRIGHT)==MARK_SCREENS);
    assert(!card_tools_row(PAGE_QUICK,M_BRIGHT));
    assert(card_mark(PAGE_PAUSE,M_FIT)==MARK_FIT && card_mark(PAGE_PAUSE,M_FF)==MARK_FAST);
    assert(card_mark(PAGE_PAUSE,M_SAVE)==MARK_SAVE && card_mark(PAGE_PAUSE,M_LOAD)==MARK_LOAD);
    assert(card_mark(PAGE_QUICK,4)==MARK_AUTO);
    assert(card_section_hit(PAGE_VIDEO,310,85)==-1);
    assert(card_section_hit(PAGE_DETAIL,520,85)==PAGE_DETAIL+1);
    assert(card_section_hit(PAGE_DETAIL+1,120,85)==PAGE_DETAIL+2);
    assert(card_section_hit(PAGE_QUICK,120,85)==-1);
    assert(card_gfx_row(PAGE_QUICK,3)==GFX_MODS && card_gfx_row(PAGE_DETAIL,4)==2);
    assert(card_key(PAGE_DETAIL,5)==DISPLAY_VERT && card_option_index(DISPLAY_VERT)==DISPLAY_VERT);
    assert(card_key(PAGE_QUICK,4)==QUICK_SCALE && card_key(PAGE_QUICK,2)==4);
    assert(card_mark(PAGE_GRAPHICS,GFX_BACK)==MARK_BACK);
    // The API row is an ordinary per-game setting, not one of the stored GLES switches.
    assert(card_key(PAGE_VIDEO,0)==CARD_API && card_gfx_row(PAGE_DETAIL,0)==-1 && card_option_index(CARD_API)==32);
    setenv("PEEL_VK_DIRECT","1",1);
    assert(!strcmp(display_renderer()->name,"Vulkan") && display_advanced_count()==3 && card_count(PAGE_DETAIL)==6);
    assert(card_key(PAGE_DETAIL,5)==DISPLAY_VERT);
    assert(display_has_pager(1) && card_key(PAGE_VIDEO,0)==CARD_API && card_gfx_row(PAGE_DETAIL+1,3)==GFX_HALF);
    for (int id=FILTER_MODE; id<FILTER_END; ++id) {
        int row=1+id-FILTER_MODE;
        assert(card_key(PAGE_VIDEO,row)==id && card_gfx_row(PAGE_VIDEO,row)==-1);
        assert(card_mark(PAGE_VIDEO,row)==peel_setting_marks[id]);
    }
    unsetenv("PEEL_VK_DIRECT");
    assert(!strcmp(display_renderer()->name,"OpenGL ES") && display_advanced_count()==4);
    puts("PASS pause icons, five tabs, advanced navigation, settings parity and bounds");
}
static struct mapped_input map_input(struct map_state *s,uint16_t raw,int x,int y,int tilted) {
    return map_sticks(s,raw,x,y,tilted?MAP_R2_BIT:0,0,0);
}
#ifdef PEEL_BACKGROUND_SAVE
static int commit_state=-1,commits,refusal;
static void put(const char *path,const char *text,time_t when) {
    FILE *f=fopen(path,"w");assert(f);fputs(text,f);fclose(f);
    struct timespec t[2]={{when,0},{when,0}};
    if(when)assert(!utimensat(AT_FDCWD,path,t,0));
}
static int capture_begin(const char *dir,const char *rom) {
    assert(!strcmp(rom,game_path) && strstr(dir,"/rescue-"));
    ++commits;
    if(refusal)return refusal;
    commit_state=-2;
    return 0;
}
static int capture_finish(int wait) {
    int rc=commit_state;
    if(rc==-2 && !wait)return rc;
    commit_state=-1;
    return rc==-2?0:rc;
}
static void commit(int rc) { if(!rc)put(checkpoint.path,"new",0); commit_state=rc; background_save(); }
static void word(const char *text) {
    static int in=-1;
    if(in<0) {
        int p[2];assert(!pipe2(p,O_NONBLOCK|O_CLOEXEC) && dup2(p[0],0)==0);
        in=p[1];
    }
    assert(write(in,text,strlen(text))==(ssize_t)strlen(text));
    (stdin_poll)(); // test-flow.h has a macro of that name
    background.next=0; // do not wait for it here
}
static void new_session(void) {
    rescue_written=rescue_loaded=rescue_pending=background_writing=background_failed=background_behind=0;
    background_frame=-1;background.wanted=0;frame_no=20000;
    memset(&checkpoint,0,sizeof checkpoint);
}
static int phone_on,phone_asked;
static int phone_motion(unsigned id,float *v) { ++phone_asked;if(phone_on)*v=10+(float)id;return phone_on; }
static void test_phone(void) {
    tilt_init(false,15);
    tilt_set(0,RETRO_SENSOR_ACCELEROMETER_ENABLE,60);tilt_set(0,RETRO_SENSOR_GYROSCOPE_ENABLE,60);
    assert(tilt_get(0,1)==-1 && !tilt_get(0,3) && phone_asked==2); // none: level, but the app knows that the game asks
    phone_on=1;
    for(unsigned i=0;i<6;i++)assert(tilt_get(0,i)==10+(float)i);
    tilt_choose(1,0);
    assert(tilt_get(0,0)==10);
    // The stick goes first while its button is held, and until it is level again.
    tilt_poll(true,false,0,0,1);assert(!tilt_get(0,0) && tilt_get(0,1)==-1);
    for(int i=1;i<20;i++)tilt_poll(true,false,32767,0,1+i/60.);
    assert(tilt_get(0,0)<-.7f);
    tilt_poll(false,false,0,0,1+20/60.);assert(tilt_get(0,0)<0);
    for(int i=21;i<40;i++)tilt_poll(false,false,0,0,1+i/60.);
    assert(tilt_get(0,0)==10 && tilt_get(0,5)==15);
    tilt_poll(true,true,32767,0,2);assert(tilt_get(0,0)==10); // F + button is a shortcut
    tilt_poll(false,false,0,0,2.1);tilt_poll(true,false,0,0,2.2);tilt_center();
    assert(tilt_get(0,0)==10);
    tilt_init(false,15);phone_on=0;
    puts("PASS phone motion, and the stick before it");
}
static char shown_picture[512];
static int show_picture(const char *path) { snprintf(shown_picture,sizeof shown_picture,"%s",path?path:"");return 0; }
static void test_picture(void) {
    char dir[]="pictures-XXXXXX",path[64];
    assert(mkdtemp(dir));setenv("PEEL_CAMERA_DIR",dir,1);
    core_camera_image=show_picture;
    const char *files[]={"another.png",".mine.part","mine.png","zoo.png"};
    for(int i=0;i<4;i++) { snprintf(path,sizeof path,"%s/%s",dir,files[i]);put(path,"x",0); }
    snprintf(path,sizeof path,"%s/mine.png",dir);
    camera_next();assert(!strcmp(shown_picture,path) && cam_pick==0); // chosen in the library: the first one
    cam_pick=-1;
    word("CAMERA\n");assert(dev_req==3);dev_req=0;
    camera_show(PEEL_CAMERA_FILE);assert(!strcmp(shown_picture,path) && cam_pick==0);
    *shown_picture=0;
    camera_show(PEEL_CAMERA_FILE);assert(!strcmp(shown_picture,path) && cam_pick==0); // replaced: read again, not turned off
    camera_next();assert(strstr(shown_picture,"another.png"));
    camera_next();assert(strstr(shown_picture,"zoo.png"));
    camera_next();assert(!*shown_picture && cam_pick==-1);
    unlink(path);
    camera_show(PEEL_CAMERA_FILE);assert(!*shown_picture && cam_pick==-1);
    core_camera_image=NULL;unsetenv("PEEL_CAMERA_DIR");
    puts("PASS an imported picture is shown and replaced");
}
static int test_background(void) {
    logf_=stderr;
    test_phone();
    test_picture();
    struct save_status s;
    struct slot_info file[3];
    logf_=stderr;
    game_path="Background.3dsx";put(game_path,"background",0);
    snprintf(savedir,sizeof savedir,"background-save");
    setenv("PEEL_BACKUP_TITLE","0004000000123400",1);
    long reserve;
    struct statvfs fs;
    assert(!statvfs(".",&fs));
    if(rescue_memory(&reserve)<RESCUE_MIN || fs.f_bavail*fs.f_frsize<(96u<<20)) {
        puts("SKIP background checkpoint: this host is short of memory or space");
        return 0;
    }
    refresh_slots();assert(slots_ready);
    save_status_take(&s);
    for(int i=0;i<3;i++) { slot_rescue_info(&file[i],&slots,i);mkdir(file[i].dir,0755);unlink(file[i].path); }
    put(slots.item[0].path,"manual",1000);
    background_core=(struct background_core){failed_state_stub,capture_begin,capture_finish};

    // Leaving keeps the state once. The result is collected in the menu.
    new_session();
    struct rescue_watch before=pressure;
    background_save();assert(!commits);
    word("MENU_OPEN\nCHECKPOINT\n");
    assert(menu_later && background.wanted);menu_later=0;
    background_save();
    assert(commits==1 && rescue_pending && background_writing && !rescue_written && !background.wanted);
    background_save();assert(rescue_pending);
    commit(0);
    assert(!rescue_pending && rescue_written && !save_status_take(&s));
    assert(!memcmp(&before,&pressure,sizeof before)); // the limits of the low-memory path are its own
    word("CHECKPOINT\n");background_save();assert(commits==1); // nothing was played since
    frame_no++;word("CHECKPOINT\n");background_save();assert(commits==2);
    assert(save_status_take(&s) && s.state=='b'); // ended before the commit
    commit(4);
    assert(background_failed && save_status_take(&s) && s.code==4);

    // Back in time, too early, or on the way out.
    new_session();commits=0;
    word("CHECKPOINT\nVISIBLE\n");background_save();assert(!commits);
    background.wanted=1;background.next=now()+60;background_save();assert(!commits && background.wanted);
    frame_no=59;word("CHECKPOINT\n");background_save();assert(!commits && !background.wanted);
    frame_no=20000;quit_req=1;word("CHECKPOINT\n");background_save();assert(!commits);quit_req=0;
    // A busy core is asked three times. Returning ends that too.
    refusal=SLOT_BUSY;
    word("CHECKPOINT\n");
    for(int i=1;i<=3;i++) { background.next=0;background_save();assert(commits==i && background.wanted==(i<3)); }
    assert(background_failed && save_status_take(&s) && s.code==SLOT_BUSY);
    word("CHECKPOINT\n");background_save();assert(background.wanted && !save_status_take(&s));
    word("VISIBLE\n");background_save();assert(commits==4);
    refusal=0;

    // Started normally after a kill: the earlier checkpoint survives a short look, in every scale mode.
    for(int mode=0;mode<3;mode++) {
        new_session();commits=0;frame_no=600;
        put(file[mode].path,"earlier",5000);
        word("CHECKPOINT\n");background_save();assert(!commits);
        background_retire();assert(!access(file[mode].path,F_OK));
        frame_no=BACKGROUND_KEEP;
        word("CHECKPOINT\n");background_save();assert(commits==1);commit(0);
        put(file[mode].path,"earlier",5000);
        background_retire();
        for(int i=0;i<3;i++)assert(access(file[i].path,F_OK));
    }
    // Going on from a quick state: only a newer one leaves the checkpoint behind.
    for(int newer=0;newer<2;newer++) {
        struct slot_info quick;
        new_session();commits=0;frame_no=600;
        put(file[1].path,"earlier",5000);
        assert(slot_quick_info(&quick,&slots,0));quick.when=5000;quick.ns=newer;
        background_resumed(&quick);assert(background_behind==newer);
        word("CHECKPOINT\n");background_save();assert(commits==newer);
        if(newer)commit(4);
        background_retire();assert(!access(file[1].path,F_OK)==!newer);
    }
    unlink(file[1].path);
    // Unless the game has saved since.
    new_session();commits=0;frame_no=600;
    put(file[2].path,"earlier",5000);
    char saves[512];
    snprintf(saves,sizeof saves,"mkdir -p 'background-save/Azahar/sdmc/Nintendo 3DS/%032d/%032d/title/00040000/00123400/data/00000001'",0,0);
    assert(!system(saves));
    snprintf(saves,sizeof saves,"background-save/Azahar/sdmc/Nintendo 3DS/%032d/%032d/title/00040000/00123400/data/00000001/main",0,0);
    put(saves,"save",4000);
    word("CHECKPOINT\n");background_save();assert(!commits);
    put(saves,"save",6000);
    word("CHECKPOINT\n");background_save();assert(commits==1);
    commit(0);background_retire();
    for(int i=0;i<3;i++)assert(access(file[i].path,F_OK));
    // Another game and the player's own slot are never touched.
    char other[320];snprintf(other,sizeof other,"%s/0123456789abcdef.ps1",file[0].dir);
    put(other,"other",5000);put(file[0].path,"mine",5000);
    new_session();background_retire();
    assert(access(file[0].path,F_OK) && !access(other,F_OK));
    struct stat st;assert(!stat(slots.item[0].path,&st) && st.st_mtime==1000 && st.st_size==6);
    // A launch for recovery keeps everything.
    background_core=(struct background_core){0};
    new_session();put(file[0].path,"mine",5000);commits=0;
    word("CHECKPOINT\n");background_save();background_retire();
    assert(!commits && !access(file[0].path,F_OK));
    for(int i=0;i<4;i++)for(int rc=0;rc<2;rc++) {
        const char *names[]={"en","ko","zh-cn","zh-hant"};
        setenv("PEEL_MENU_LANGUAGE",names[i],1);
        assert(!strstr(rescue_text(rc),"mergency") && !strstr(rescue_text(rc),"긴급"));
    }
    puts("PASS checkpoint when the app is left: once, cancelled, refused, passed over, retired");
    return 0;
}
#endif
int main(int argc,char** argv) {
#ifdef PEEL_BACKGROUND_SAVE
    return test_background();
#endif
    test_menu_icons();
    struct map_state ms=map_controls;
    ms.config.target[0]=MAP_STICK;ms.config.target[1]=MAP_RIGHT;
    for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
        unsigned bits=(dx<0?64:dx?128:0)|(dy<0?16:dy?32:0);
        struct mapped_input a=map_sticks(&ms,bits,27500,-8456,0,-dx*22000,-dy*22000);
        assert(a.buttons==((dx>0?64:dx?128:0)|(dy>0?16:dy?32:0)));
        assert(a.rx==dx*(dy?23170:32767) && a.ry==dy*(dx?23170:32767));
        assert(a.x==27500 && a.y==-8456);
    }
    assert(map_sticks(&ms,0,0,0,0,-11500,0).buttons==64);
    assert(!map_sticks(&ms,0,0,0,0,-9500,0).buttons);
    ms.config.target[1]=MAP_DPAD;
    struct mapped_input normal=map_sticks(&ms,128,0,0,0,18777,0);
    assert(normal.buttons==128 && normal.rx==18777);
    puts("PASS right stick swap, eight directions, independent left stick and analog passthrough");
    ms.config.target[0]=MAP_DPAD;ms.config.target[1]=MAP_STICK;
    for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++){
        unsigned bits=(dx<0?64:dx?128:0)|(dy<0?16:dy?32:0);
        struct mapped_input a=map_input(&ms,bits,dx*17500,dy*17500,0);
        assert(a.buttons==bits);
        assert(a.x==dx*(dy?23169:32767) && a.y==dy*(dx?23169:32767));
    }
    assert(map_input(&ms,240,12000,0,0).buttons==128);
    assert(!map_input(&ms,240,9500,0,0).buttons);
    assert(!map_input(&ms,240,12000,0,0).buttons);
    assert(!map_input(&ms,TILT_R2,32000,0,1).buttons);
    ms.config.target[2]=ms.config.target[3]=9;
    assert(map_input(&ms,257,0,0,0).buttons==512);
    assert(map_input(&ms,1,0,0,0).buttons==512);
    assert(!map_input(&ms,0,0,0,0).buttons);
    ms.wait_neutral=1;
    assert(map_input(&ms,1,32000,0,0).buttons==512 && ms.wait_neutral);
    assert(map_input(&ms,128,32000,0,0).x==32767 && ms.wait_neutral);
    assert(!map_input(&ms,0,32000,0,0).buttons && ms.wait_neutral);
    assert(map_input(&ms,1,0,0,0).buttons==512 && !ms.wait_neutral);
    puts("PASS remapping, eight directions, hysteresis, tilt, duplicate buttons and neutral guard");
    logf_=stderr;
    struct map_state filtered=map_controls;
    filtered.deadzone_pct=15;
    for(int sign=-1;sign<=1;sign+=2) {
        struct mapped_input m=map_sticks(&filtered,0,sign*32767,-sign*4915,0,sign*4915,-sign*4916);
        assert(m.x==sign*32767 && !m.y && !m.rx && m.ry==-sign*4916);
        m=map_sticks(&filtered,0,sign*23000,-sign*23000,0,0,0);
        assert(m.x==sign*23000 && m.y==-sign*23000);
    }
    filtered.deadzone_pct=35;
    assert(!map_input(&filtered,0,-11468,11468,0).x);
    filtered.config.target[1]=MAP_STICK;
    assert(map_input(&filtered,64,0,0,0).x==-32767);
    filtered.deadzone_pct=0;
    assert(map_input(&filtered,0,-1,2,0).x==-1);
    puts("PASS per-axis drift filtering, threshold, sign, diagonals, D-pad and zero bypass");
    for(int x=-32767;x<=32767;x+=151)for(int y=-32767;y<=32767;y+=131) {
        struct mapped_input m=map_input(&filtered,0,x,y,0);
        assert(m.x*m.x + m.y*m.y <= 32767*32767);
        if(x*x+y*y<=32767*32767)assert(m.x==x && m.y==y);
        else {
            assert(m.x*m.x + m.y*m.y >= 32765*32765);
            assert(x*m.x+y*m.y>0 && abs(x*m.y-y*m.x)<=abs(x)+abs(y));
        }
    }
    puts("PASS Circle Pad radius, angle, signs and exact in-range movement");
    test_scripted_stick();
    test_stick_pairs();
    test_pointer_release();
    diagnostic_enabled=1;
    map_controls.deadzone_pct=15;
    for(int dx=-1;dx<=1;dx+=2)for(int dy=-1;dy<=1;dy+=2) {
        for(int i=0;i<4;i++)stick[i]=before_cal[i]=(i%2?dy:dx)*(i<2?23000:4700);
        mapped=map_sticks(&map_controls,0,stick[0],stick[1],0,stick[2],stick[3]);
        diagnostic_axes(0);
        int dir=4+2*(dy>0)+(dx>0);
        assert(axes_seen[0][dir].out[0]==dx*23000 && axes_seen[0][dir].out[1]==dy*23000);
        assert(axes_seen[1][dir].raw[0]==dx*4700 && axes_seen[1][dir].dirty);
        assert(!axes_seen[1][dir].out[0] && !axes_seen[1][dir].out[1]);
    }
    diagnostic_flush_axes();
    memset(axes_seen,0,sizeof axes_seen);
    diagnostic_enabled=0;
    diagnostic_axes(0);
    assert(!axes_seen[0][7].dirty);
    memset(stick,0,sizeof stick);memset(before_cal,0,sizeof before_cal);
    map_controls.deadzone_pct=0;
    puts("PASS diagonal examples, small right-stick drift, post-filter output and opt-out");
    test_pad_recovery();
    test_tilt();
    test_panel();
    test_hud();
    test_display();
    test_rooms();
    unsetenv("PEEL_REC");
    assert(!media_enabled() && !media_action(1,256) && !rec_req);
    assert(!media_action(0,256) && media_enabled());
    assert(media_action(1,256) && rec_req);
    rec_req=0;
    assert(!media_action(0,256) && !media_enabled());
    assert(!media_action(2,256) && !media_action(3,256) && !dev_req);
    assert(media_reason_for(1)==MEDIA_PERMISSION && media_reason_for(2)==MEDIA_CORE);
    setenv("PEEL_CAMERA_DIR","data/peel/empty-camera",1);
    setenv("PEEL_AMIIBO_DIR","data/peel/empty-tags",1);
    core_camera_image=core_amiibo_load=fake_file;
    core_amiibo_remove=fake_remove_tag;core_amiibo_waiting=idle_reader;
    assert(media_reason_for(2)==MEDIA_NO_IMAGE && media_reason_for(3)==MEDIA_WAIT);
    core_amiibo_waiting=fake_reader;
    assert(media_reason_for(3)==MEDIA_NO_TAG && !media_action(3,256) && !dev_req);
    core_camera_image=core_amiibo_load=NULL;
    core_amiibo_remove=NULL;core_amiibo_waiting=NULL;
    unsetenv("PEEL_CAMERA_DIR");unsetenv("PEEL_AMIIBO_DIR");
    puts("PASS recording opt-in, menu action, disable and missing device API");
    assert(argc==3);
    test_fit_notice(argv[2]);
    test_memory_sample();
    test_sleep_save();
    test_quick_save();
    test_rescue_pressure();
    test_save_status();
    test_rescue_begin();
    test_fence();
    test_storm();
    test_storm_border();
    test_session();
    test_timing();
    logf_=stderr;
    const char* profile=argv[1];
    for (int i=0;i<GFX_GPU;i++) unsetenv(gl_names[i]);
    FILE *legacy=fopen("peel-gles.cfg","w");
    assert(legacy && fputs("v1 1 1 5 1 0\n",legacy)>=0 && fclose(legacy)==0);
    gl_options_load(".");
    assert(picks[2]==5 && !picks[GFX_HALF] && !strcmp(getenv("AZAHAR_GL_HALF_SCALE_TARGETS"),"0"));
    assert(gl_adjust(GFX_HALF,1)==0 && picks[GFX_HALF]);
    assert(!strcmp(getenv("AZAHAR_GL_HALF_SCALE_TARGETS"),"0"));
    unsetenv(gl_names[GFX_HALF]);
    gl_options_load(".");
    assert(!strcmp(getenv("AZAHAR_GL_HALF_SCALE_TARGETS"),"1"));
    assert(gl_adjust(GFX_HALF,-1)==0 && !picks[GFX_HALF]);
    assert(card_open(profile));
    struct card_row ahead;
    assert(card_key(PAGE_DETAIL+1,3)==DISPLAY_LOOKAHEAD);
    assert(card_get(DISPLAY_LOOKAHEAD,0,&ahead) && !ahead.index);
    card_close();
    setenv("PEEL_GAME_LOOKAHEAD","1",1);
    assert(card_open(profile) && card_get(DISPLAY_LOOKAHEAD,0,&ahead) && ahead.index && !ahead.custom);
    assert(card_change(DISPLAY_LOOKAHEAD,1,-1));
    card_close();
    assert(card_open(profile) && card_get(DISPLAY_LOOKAHEAD,0,&ahead) && !ahead.index && ahead.custom);
    assert(card_change(DISPLAY_LOOKAHEAD,0,-1) && card_get(DISPLAY_LOOKAHEAD,0,&ahead) && ahead.index);
    unsetenv("PEEL_GAME_LOOKAHEAD");
    card_close();
    struct card_row slider;
    setenv("PEEL_GAME_PRESET","peel_3d_slider = on\n",1);
    assert(card_open(profile) && card_get(DISPLAY_SLIDER,0,&slider) && slider.index && !slider.custom);
    assert(card_get(DISPLAY_TIMING,0,&slider) && !slider.index);
    assert(card_change(DISPLAY_SLIDER,1,-1) && card_get(DISPLAY_SLIDER,0,&slider) && !slider.index && slider.custom);
    assert(card_change(DISPLAY_SLIDER,0,-1) && card_get(DISPLAY_SLIDER,0,&slider) && slider.index && !slider.custom);
    unsetenv("PEEL_GAME_PRESET");
    card_close();
    assert(card_open(profile));
    int inherited;
    assert(card_gpu_mode(&inherited) && inherited);
    assert(!card_graphics_change(GFX_GPU,-1) && !card_gpu_mode(&inherited) && !inherited);
    card_close();
    assert(card_open(profile) && !card_gpu_mode(&inherited) && !inherited);
    assert(!card_graphics_change(GFX_GPU,0) && card_gpu_mode(&inherited) && inherited);
    card_close();
    setenv("PEEL_GAME_CPU_GS","1",1);
    assert(card_open(profile) && !card_gpu_mode(&inherited) && inherited==2);
    assert(!card_graphics_change(GFX_GPU,1) && card_gpu_mode(&inherited) && !inherited);
    assert(!card_graphics_change(GFX_GPU,0) && !card_gpu_mode(&inherited) && inherited==2);
    unsetenv("PEEL_GAME_CPU_GS");
    card_close();
    assert(card_open(profile) && card_gpu_mode(&inherited) && inherited==1);
    assert(card_graphics_change(GFX_HALF,1)==0 && card_half_override(profile)==1);
    setenv("PEEL_GAME_SETTINGS",profile,1);
    unsetenv(gl_names[GFX_HALF]); gl_options_load(".");
    assert(!picks[GFX_HALF] && !strcmp(getenv(gl_names[GFX_HALF]),"1"));
    assert(card_graphics_change(GFX_HALF,1)==0 && card_half_override(profile)==0);
    assert(card_graphics_change(GFX_HALF,0)==0 && card_half_override(profile)==-1);
    unsetenv(gl_names[GFX_HALF]); gl_options_load(".");
    assert(!strcmp(getenv(gl_names[GFX_HALF]),"0"));
    setenv("PEEL_GAME_HALF","1",1);
    unsetenv(gl_names[GFX_HALF]); gl_options_load(".");
    assert(!picks[GFX_HALF] && !strcmp(getenv(gl_names[GFX_HALF]),"1"));
    assert(!card_graphics_change(GFX_HALF,1) && !card_graphics_change(GFX_HALF,1) && card_half_override(profile)==0);
    unsetenv(gl_names[GFX_HALF]); gl_options_load(".");
    assert(!strcmp(getenv(gl_names[GFX_HALF]),"0"));
    assert(!card_graphics_change(GFX_HALF,0) && card_half_override(profile)==-1);
    unsetenv("PEEL_GAME_HALF"); unsetenv(gl_names[GFX_HALF]); gl_options_load(".");
    assert(!strcmp(getenv(gl_names[GFX_HALF]),"0"));
    unsetenv("PEEL_GAME_SETTINGS");
    assert(card_sounds_enabled());
    FILE* cfg=fopen("data/banana/settings.conf","w");
    assert(cfg); fputs("sounds = off\n",cfg); fclose(cfg);
    assert(card_open(profile) && !card_sounds_enabled());
    cfg=fopen("data/banana/settings.conf","w");
    assert(cfg); fputs("sounds = on\n",cfg); fclose(cfg);
    assert(card_open(profile));
    relaunch_begin(profile);
    assert(card_sounds_enabled());
    puts("PASS pause cue sounds-off preference");
    assert(card_animations_enabled());
    cfg=fopen("data/peel/settings.conf","a");
    assert(cfg); long oldSize=ftell(cfg);
    fputs("peel_menu_animations = off\n",cfg); fclose(cfg);
    assert(card_open(profile) && !card_animations_enabled());
    struct PeelMotion instant={0};
    peel_aim(&instant,46,78,10,1);
    peel_aim(&instant,146,88,20,card_animations_enabled());
    assert(!peel_moving(&instant,20) && instant.fromX==146 && instant.fromY==88);
    assert(!truncate("data/peel/settings.conf",oldSize));
    assert(card_open(profile) && card_animations_enabled());
    puts("PASS pause menu follows animation preference");
    snd_pcm_t* sink=NULL;
    assert(!snd_pcm_open(&sink,"null",SND_PCM_STREAM_PLAYBACK,SND_PCM_NONBLOCK));
    assert(!snd_pcm_set_params(sink,SND_PCM_FORMAT_S16_LE,SND_PCM_ACCESS_RW_INTERLEAVED,2,48000,1,10000));
    for(int i=0;i<3;i++) {
        assert(!snd_pcm_drop(sink));
        card_cue(sink,CARD_SELECT);
        for(int j=0;j<20 && snd_pcm_state(sink)!=SND_PCM_STATE_RUNNING;j++)usleep(5000);
        assert(snd_pcm_state(sink)==SND_PCM_STATE_RUNNING);
        for(int j=0;j<40;j++)card_cue(sink,CARD_MOVE);
        card_close();
        assert(snd_pcm_state(sink)==SND_PCM_STATE_RUNNING);
        assert(!snd_pcm_drop(sink) && !snd_pcm_prepare(sink));
        assert(card_open(profile));
    }
    snd_pcm_close(sink);
    puts("PASS repeated pause cues, 10ms ALSA null buffer and game stream handoff");
    assert(!pm_fonts_open(argv[2]));
    extern void keyboard_fixture(int);
    const char* images[]={"keyboard-en.rgb","keyboard-ko.rgb","keyboard-num.rgb","keyboard-symbols.rgb",
                           "keyboard-hans.rgb","keyboard-hant.rgb","keyboard-hira.rgb","keyboard-kata.rgb","keyboard-caps.rgb"};
    const int languages[]={0,1,2,3,2,3,0,0,1};
    for(int page=0;page<9;page++) {
        keyboard_fixture(page);
        assert(keyboard_pending());
        pm_light=page==2;
        for(int w=640;w<=1024;w+=384) {
            int h=w*3/4;
            uint32_t* rgb=malloc(w*h*4);
            assert(rgb);
            keyboard_paint(rgb,w,h,languages[page]);
            const struct keyboard_view* v=keyboard_display(languages[page]);
            int globes=0;
            for(int idx=0;idx<v->count;idx++){
                const struct keyboard_key* k=&v->keys[idx];
                if(k->action==KB_LANGUAGE){
                    globes++;
                    assert(pm_textw(19,1,k->label)<=pm_u(k->w-52));
                }
                assert(k->action!=KB_HANS && k->action!=KB_HANT && k->action!=KB_HANGUL);
                if(k->action==KB_SPACE)assert(k->w>=238);
            }
            assert(globes==(page==2?0:1));
            if(page==8){
                assert(v->shift==KB_LOCKED && !strcmp(v->tail,"PEEL"));
                for(int i=0;i<4;i++){
                    const char* label=keyboard_display(i)->keys[29].label;
                    assert(v->keys[29].action==KB_SHIFT && pm_textw(i>=2?18:17,1,label)<=pm_u(54));
                }
                v=keyboard_display(languages[page]);
            }
            if(page==4 || page==5){
                assert(v->keys[1].action==KB_CANDIDATE);
                assert(!strcmp(v->keys[1].label,page==4?"好":"國"));
            }
            if(page==6 || page==7)assert(!strcmp(v->tail,page==6?"こんにちは":"ピール"));
            assert(v->count && !keyboard_input(0,0,0));
            for(int i=0;i<v->count;i++) {
                const struct keyboard_key* k=&v->keys[i];
                assert(k->x>=0 && k->x+k->w<=640 && k->y>=0 && k->y+k->h<=440);
                for(int j=0;j<i;j++) {
                    const struct keyboard_key* p=&v->keys[j];
                    assert(k->x>=p->x+p->w || k->y>=p->y+p->h);
                }
            }
            if(w==640) {
                FILE* file=fopen(images[page],"wb");assert(file);
                assert(fwrite(rgb,4,w*h,file)==w*h);fclose(file);
            }
            if(page==2)assert(!keyboard_input(2,-1,-1));
            else {
                int used=v->used,focus=v->focus,mode=v->mode;
                assert(keyboard_input(2,-1,-1));
                assert(v->picker && v->current==v->cursor);
                if(page==0){pm_light=1;assert(keyboard_input(32,-1,-1));}
                keyboard_paint(rgb,w,h,languages[page]);
                for(int i=0;i<KB_LANG_COUNT;i++){
                    const struct keyboard_key* r=&v->languages[i];
                    assert(r->x>=132 && r->x+r->w<=508 && r->y>=84 && r->y+r->h<=404);
                    assert(pm_textw(21,1,r->label)<=pm_u(r->w-74));
                    if(i)assert(v->languages[i-1].y+v->languages[i-1].h<=r->y);
                }
                if(w==640 && page<2){
                    FILE* f=fopen(page?"keyboard-picker-ko.rgb":"keyboard-picker-en.rgb","wb");
                    assert(f && fwrite(rgb,4,w*h,f)==w*h);fclose(f);
                }
                assert(keyboard_input(1,-1,-1));v=keyboard_display(languages[page]);
                assert(!v->picker && v->used==used && v->focus==focus && v->mode==mode);
                pm_light=0;
            }
            free(rgb);
        }
    }
    keyboard_fixture(-1);pm_px=NULL;pm_light=0;
    puts("PASS language picker bounds, dismissal, six choices, single globe and wider Space");
    puts("PASS SWKBD eight layouts, bounds, both themes and both panel sizes");
    struct play_clock c={0};
    card_start(&c,120); card_pause(&c,143);
    card_pause(&c,170); card_start(&c,200); card_pause(&c,206);
    assert(c.elapsed==29);
    assert(!card_commit(profile,0));
    assert(card_commit(profile,3600) && card_commit(profile,29));
    assert(card_tab(30,30)==0 && card_tab(185,52)==1 && card_tab(285,52)==2 && card_tab(450,30)==PAGE_INPUT && card_tab(530,30)==PAGE_SYSTEM);
    assert(card_tab(621,26)==-1 && card_footer(355,452)==2);
    assert(card_footer(197,444)==1 && card_footer(501,454)==0);
    assert(card_adjust(0,1) && card_adjust(1,1) && fit_pick==FIT_STRETCH);
    assert(card_adjust(4,1) && fps_on);
    assert(card_adjust(4,0) && !fps_on);
    assert(!card_adjust(CONTROL_TILT+1,1));
    for(int i=FILTER_MODE;i<FILTER_END;++i) {
        int row=1+i-FILTER_MODE;
        assert(card_key(PAGE_VIDEO,row)==i && card_gfx_row(PAGE_VIDEO,row)==-1);
        struct card_row before,after;
        assert(card_get(i,1,&before) && !before.custom);
        assert(card_adjust(i,1) && card_get(i,1,&after) && after.custom && before.index!=after.index);
        assert(card_adjust(i,0) && card_get(i,1,&after) && !after.custom && before.index==after.index);
    }
    puts("PASS filter profile edits and reset from pause");
    struct card_row level;
    assert(card_get(card_key(PAGE_SYSTEM,5),0,&level) && level.index==75);
    assert(card_adjust(CARD_MENU_VOLUME,-1) && card_get(CARD_MENU_VOLUME,1,&level) && level.index==70);
    assert(card_adjust(CARD_MENU_VOLUME,0) && card_get(CARD_MENU_VOLUME,0,&level) && level.index==75);
    for (int i=6;i<=CONTROL_TILT;i++) {
        struct card_row before, after;
        assert(card_get(i,0,&before));
        assert(card_adjust(i,1) && card_get(i,0,&after) && after.custom && after.index!=before.index);
        assert(card_adjust(i,0) && card_get(i,0,&after) && !after.custom && after.index==before.index);
    }
    fps_on=1;
    assert(card_adjust(4,1) && fps_on==2);
    overlay_toggle(); assert(!fps_on);
    overlay_toggle(); assert(fps_on==2);
    assert(card_adjust(4,1) && fps_on==3);
    assert(card_adjust(4,1) && !fps_on);
    for(int step=0;step<5;step++) {
        struct card_row speed;
        assert(card_adjust(CONTROL_FF_LIMIT,1) && ff_limit==(step+2)%5);
        assert(card_get(CONTROL_FF_LIMIT,0,&speed) && speed.index==ff_limit);
    }
    assert(card_adjust(CONTROL_FF_LIMIT,0) && ff_limit==1);
    assert(card_adjust(4,0));
    assert(card_pin(NULL,NULL,0,0)==0);
    struct card_row r;
    assert(card_get(0,0,&r) && r.custom && !strcmp(r.value,"1.25×"));
    assert(card_get(4,0,&r) && !r.custom);
    assert(!card_get(-1,0,&r));
    assert(card_get(QUICK_SCALE,1,&r) && !r.index && card_scale_ready());
    assert(card_adjust(QUICK_SCALE,1) && card_scale_mode(profile)==1);
    assert(card_adjust(0,-1) && card_scale_ready());
    assert(card_adjust(0,-1) && !card_scale_ready() && card_scale_mode(profile)==0);
    assert(!card_adjust(QUICK_SCALE,1));
    assert(card_adjust(QUICK_SCALE,0));
    assert(card_adjust(0,1) && card_scale_ready());
    assert(card_adjust(QUICK_SCALE,-1) && card_scale_mode(profile)==2);
    assert(card_adjust(QUICK_SCALE,-1) && card_scale_mode(profile)==1);
    assert(card_adjust(QUICK_SCALE,0) && card_scale_mode(profile)==0);
    assert(card_adjust(0,1) && card_scale_ready());
    enum { W=400,H=480 };
    unsigned char* buf=calloc(W*H,4);
    assert(buf);
    for (int y=0;y<H;++y) for (int x=0;x<W;++x) {
        unsigned char* p=buf+4*((H-1-y)*W+x);
        p[0]=y<240?32:112;
        p[1]=x%255; p[2]=y%255;
    }
    assert(!card_pin(NULL,buf,W,H) && !card_pin(profile,NULL,W,H));
    assert(card_pin(profile,buf,W,H));
    for (int w=640;w<=1024;w+=384) {
        int h=w*3/4;
        uint32_t* image=calloc(w*h*2,4),*bg=calloc(w*h*2,4);
        assert(image && bg);
        card_preview(bg,w,h,buf,W,H,240,0,0,0,w,h);
        assert(bg[0]==0x200000 && (bg[w*h-1]&255)==239);
        card_preview(bg,w,h,buf,W,H,240,40,0,4,w,h-8);
        assert(!bg[0] && bg[4*w]==0x202800);
        for (int l=0;l<4;++l) {
            struct pm_view v={.page=1,.lang=l,.sel=0,.profile=1};
            card_quick_view(&v);
            assert(v.n==QUICK_COUNT && v.value[0][0]=='*');
            pm_draw(image,w,w,h,bg,&v);
            assert(image[w*h+pm_u(88)*w+pm_u(28)]==PM_ACCENT);
            assert(image[w*h+pm_u(5)*w+pm_u(5)]==PM_HERO && image[2*w*h-1]==PM_HERO);
            assert(!memcmp(image,bg,w*h*4));
            for(int page=1;page<=tool_pages();page++) {
                struct tool_view tools={.page=page};
                if(page==2) {lobby.state=0;lobby.problem=0;lobby.field=0;}
                tools_draw(&tools,l);
                assert(image[w*h+pm_u(90)*w+pm_u(28)]==PM_ACCENT);
                assert(image[w*h+pm_u(90)*w+pm_u(10)]==PM_ACCENT);
                assert(image[w*h+pm_u(5)*w+pm_u(5)]==PM_HERO && image[2*w*h-1]==PM_HERO);
                assert(!memcmp(image,bg,w*h*4));
                char capture[80];
                snprintf(capture,sizeof capture,"tools-%d-%d-%d.rgb",page,w,l);
                FILE *out=fopen(capture,"wb");
                assert(out && fwrite(image+w*h,4,w*h,out)==(size_t)w*h && !fclose(out));
                for(int row=2;page==1 && row<tool_count(1);row++) {
                    tools.row=row;
                    tools_draw(&tools,l);
                    assert(image[w*h+pm_u(88+tool_step(1)*row)*w+pm_u(28)]==PM_ACCENT);
                    snprintf(capture,sizeof capture,"display-%d-%d-%d.rgb",row,w,l);
                    out=fopen(capture,"wb");
                    assert(out && fwrite(image+w*h,4,w*h,out)==(size_t)w*h && !fclose(out));
                }
            }
            ach_menu_check(image,bg,w,h,l);
            for(int i=0;i<MARK_COUNT;i++){
                const char* guide=setting_guide(i,l);
                if(guide)assert(pm_textw(15,1,guide)<=pm_u(253));
            }
            for(int light=0;light<=1;light++){
                pm_light=light;
                struct tool_view t={.page=2};
                lobby.state=2;
                room_status_text("{\"address\":\"192.0.2.1\",\"port\":24872,\"members\":[{\"nick\":\"Player1\"},{\"nick\":\"Player2\"},{\"nick\":\"Player3\"},{\"nick\":\"Player4\"}]}",&lobby.info);
                assert(lobby.info.count==4);
                tools_draw(&t,l);
                assert(!memcmp(image,bg,w*h*4));
                char file[96];snprintf(file,sizeof file,"room-cards-%d-%d-%d.rgb",w,l,light);
                FILE* card=fopen(file,"wb");
                assert(card && fwrite(image+w*h,4,w*h,card)==(size_t)w*h && !fclose(card));
                lobby.state=0;memset(&lobby.info,0,sizeof lobby.info);
            }
            pm_light=0;
            for (int fit=0;fit<FIT_N;fit++) {
                assert(pm_textw(15,1,fit_help(fit,l))<pm_u(570));
                v.sel=1;
                v.help[1]=fit_help(fit,l);
                snprintf(v.value[1],48,"%s",card_live_value(1,fit,l));
                pm_draw(image,w,w,h,bg,&v);
                fit_caption(fit,l);
                assert(pm_oy==h && memcmp(image,bg,w*h*4));
            }
            v.sel=0;card_quick_view(&v);
            pm_bg(bg,w,0,w,h,buf,W,H,0,0,W,240);
            pm_bg(bg,w,h,w,h,buf,W,H,40,240,320,240);
            v.details=1;
            v.temperatures=(struct overlay_temps){54,42};
            pm_title(v.title,NULL,"test_title.3ds");
            assert(!strcmp(v.title,"test title"));
            const char *renamed="별빛 정원과 종이별 이야기_2.0 • A garden in the clouds 星空冒險物語";
            pm_title(v.title,renamed,"game.3ds");
            assert(!strcmp(v.title,renamed));
            snprintf(v.sub,sizeof v.sub,"1×   ·   %s",display_renderer()->name);
            v.battery=75;
            snprintf(v.clock,sizeof v.clock,"12:34");
            pm_draw(image,w,w,h,bg,&v);
            if(w==640 && l==1) {
                FILE *info=fopen("info-ko.rgb","wb");
                assert(info && fwrite(image,4,w*h,info)==(size_t)w*h);
                fclose(info);
            }
            v.details=0;
            if (w==640 && (l==0 || l==1)) {
                FILE* f=fopen(l?"quick-ko.rgb":"quick-en.rgb","wb");
                assert(f && fwrite(image+w*h,4,w*h,f)==(size_t)w*h);
                fclose(f);
            }
            if (w==640 && l==1) {
                pm_light=1;
                pm_bg(bg,w,h,w,h,buf,W,H,40,240,320,240);
                pm_draw(image,w,w,h,bg,&v);
                assert(image[w*h+pm_u(88)*w+pm_u(28)]==PM_ACCENT);
                FILE *light=fopen("pause-light.rgb","wb");
                assert(light && fwrite(image+w*h,4,w*h,light)==(size_t)w*h);
                fclose(light);
                pm_light=0;
                pm_bg(bg,w,h,w,h,buf,W,H,40,240,320,240);
            }
            for (int page=PAGE_VIDEO;page<PAGE_DETAIL+display_advanced_count();page++) {
                if(page==PAGE_GRAPHICS)continue;
                v.page=page; v.sel=page==PAGE_INPUT?3:page==PAGE_SYSTEM?5:0;
                card_quick_view(&v);
                assert(v.n==card_count(page));
                assert(card_row_y(page,v.n,v.n-1)+card_row_h(page,v.n,v.n-1)<=360);
                for (int row=0;row<v.n;++row) {
                    int side=0,y=card_row_y(page,v.n,row),height=card_row_h(page,v.n,row);
                    assert(card_hit(page,320,y+height/2,v.n,&side)==row);
                    assert(card_hit(page,320,y+height,v.n,&side)==-1);
                }
                for (int idx=0;idx<v.n;idx++) assert(v.label[idx] && v.value[idx][0]);
                pm_draw(image,w,w,h,bg,&v);
                if(w==640) {
                    char file[64];
                    snprintf(file,sizeof file,"icons-game-%d-%d.rgb",l,page);
                    FILE *shot=fopen(file,"wb");
                    assert(shot && fwrite(image+w*h,4,w*h,shot)==(size_t)w*h && !fclose(shot));
                }
                if (page==PAGE_INPUT) {
                    v.sel=CONTROL_FF_AUDIO-card_first(PAGE_INPUT);
                    assert(card_adjust(CONTROL_FF_AUDIO,1));
                    card_quick_view(&v);
                    assert(v.n==7 && v.stepper[v.sel] && !v.stepper[6] && !card_mapping_row(page,v.sel));
                    struct card_row audio;
                    assert(card_get(CONTROL_FF_AUDIO,l,&audio) && audio.index==1);
                    pm_draw(image,w,w,h,bg,&v);
                    if (w==640) {
                        char name[55];snprintf(name,sizeof name,"ff-audio-pause-%d.rgb",l);
                        FILE* f=fopen(name,"wb");
                        assert(f && fwrite(image+w*h,4,w*h,f)==(size_t)w*h && !fclose(f));
                    }
                    assert(card_adjust(CONTROL_FF_AUDIO,0));
                    assert(card_get(CONTROL_FF_AUDIO,l,&audio) && audio.index==0);
                    v.sel=CONTROL_FF_LIMIT-card_first(PAGE_INPUT);
                }
                if (w==640 && l==1 && page==PAGE_INPUT) {
                    assert(card_adjust(CONTROL_FF_LIMIT,1) && ff_limit==2);
                    card_quick_view(&v);
                    pm_draw(image,w,w,h,bg,&v);
                    assert(card_adjust(CONTROL_FF_LIMIT,0) && ff_limit==1);
                    FILE* f=fopen("speed-ko.rgb","wb");
                    assert(f && fwrite(image+w*h,4,w*h,f)==(size_t)w*h);
                    fclose(f);
                    v.sel=CONTROL_TILT-card_first(PAGE_INPUT);
                    assert(card_adjust(CONTROL_TILT,1) && tilt.enabled);
                    card_quick_view(&v);
                    assert(v.n==7 && !strcmp(v.value[v.sel],"* R2"));
                    assert(card_adjust(CONTROL_TILT,1) && tilt_mode()==2);
                    card_quick_view(&v);
                    assert(!strcmp(v.value[v.sel],"* L2"));
                    pm_draw(image,w,w,h,bg,&v);
                    f=fopen("tilt-pause.rgb","wb");
                    assert(f && fwrite(image+w*h,4,w*h,f)==(size_t)w*h);
                    fclose(f);
                    assert(card_adjust(CONTROL_TILT,0) && !tilt.enabled);
                }
            }
            v.page=PAGE_GRAPHICS;
            v.details=1;
            mod_count=1;
            mod_id=0x0004000012345678ULL;
            strcpy(mod_name,".off");
            gl_options_view(&v,l,1);
            for (int i=0;i<=GFX_MODS;i++) {
                struct card_text expected=card_graphics_text(i,l);
                assert(expected.label && expected.help && *expected.help);
                assert(!strcmp(v.label[i],expected.label));
                if (i==GFX_MODS) assert(strstr(v.help[i],"0004000012345678"));
                assert(strstr(v.help[i],expected.help));
                char lines[3][HELP_BYTES];
                double size=18;
                int n=help_wrap(v.help[i],pm_u(544),lines,3,pm_help_width,&size);
                assert(n>0 && !strstr(lines[n-1],"…"));
                v.sel=i;
                pm_draw(image,w,w,h,bg,&v);
                if (l==1 && w==640) {
                    char path[80];
                    snprintf(path,sizeof path,"gfx-info-ko-%d.rgb",i);
                    FILE* f=fopen(path,"wb");
                    assert(f && fwrite(image,4,w*h,f)==(size_t)w*h);
                    fclose(f);
                }
            }
            strcpy(mod_name,"테스트프로필테스트프로필테스트프로필테스트프로필테스트프로필");
            gl_options_view(&v,l,1);
            assert(strstr(mod_info,"0004000012345678") && strstr(mod_info,card_graphics_text(GFX_MODS,l).help));
            mod_count=-1;
            option_error=1;
            gl_options_view(&v,l,1);
            assert(!strcmp(v.help[GFX_MODS],v.help[GFX_HALF]));
            option_error=0;
            v.sel=GFX_HALF;
            gl_options_view(&v,l,1);
            assert(!strcmp(v.help[GFX_MODS],card_graphics_text(GFX_MODS,l).help));
            assert(v.n==GFX_ROWS && v.stepper[GFX_HALF] && v.stepper[GFX_MODS] && !v.stepper[GFX_BACK]);
            for (int i=0;i<GFX_ROWS;++i) {
                int side=0, y=pm_row_y(v.n,i);
                assert(pm_hit(560,y+18,v.n,&side)==i && side==1);
                assert(pm_hit(560,y+pm_row_h(v.n,i),v.n,&side)==-1);
            }
            assert(pm_row_y(v.n,GFX_BACK)+pm_row_h(v.n,GFX_BACK)<PM_FOOT_Y);
            pm_draw(image,w,w,h,bg,&v);
            if (l==1 && w==640) {
                FILE* f=fopen("graphics-ko.rgb","wb");
                assert(f && fwrite(image+w*h,4,w*h,f)==(size_t)w*h);
                fclose(f);
            }
        }
        free(image); free(bg);
    }
    pm_fonts_close();
    card_close();
    test_flow(profile,argv[2],buf);
    free(buf);
    pm_fonts_close();
    card_close();
    assert(!card_open(NULL));
    assert(card_graphics_text(GFX_HALF,1).help && !card_graphics_text(GFX_BACK,1).help);
    puts("PASS graphics help, profile ID, save error and direct launch");
    puts("PASS active time, settings, touch targets, dual frame, 4 languages and both panel sizes");
}
