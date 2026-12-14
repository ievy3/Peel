// SPDX-License-Identifier: GPL-3.0-or-later
#define main emulate
#include "peel.c"
#undef main
#include <assert.h>
#include "test-flow.h"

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
    assert(!ff_deadline(&clock,4,60,0,0) && !clock.deadline);
    assert(!ff_deadline(&clock,1,0,0,0));
    struct overlay_temps both={100,150};
    struct overlay_text label=overlay_glyphs(120,200,both);
    assert(label.count==OVERLAY_CAPACITY && label.glyph[0]==022222);
    assert(label.cpu_at==9 && label.gpu_at==19);
    assert(label.glyph[label.cpu_at]==074447 && label.glyph[label.gpu_at]==034557);
    label=overlay_glyphs(60,100,(struct overlay_temps){-1,-1});
    assert(label.count==7 && label.cpu_at<0 && label.gpu_at<0);
    label=overlay_glyphs(60,100,(struct overlay_temps){-1,47});
    assert(label.count==16 && label.cpu_at<0 && label.gpu_at==8);
    label=overlay_glyphs(60,100,(struct overlay_temps){42,-1});
    assert(label.count==16 && label.cpu_at==8 && label.gpu_at<0);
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
    assert(temperature_read("missing.temp")==-1);
    FILE* f=fopen("temp.test","w"); assert(f); fputs("64700\n",f); fclose(f);
    assert(temperature_read("temp.test")==65);
    f=fopen("temp.test","w"); assert(f); fputs("9999999",f); fclose(f);
    assert(temperature_read("temp.test")==-1);
    puts("PASS fast-forward latch, 60 simulated seconds per limit, no catch-up, temperature and FPS glyphs");
}

static void test_timing(void) {
    // Drive the same KMS callback used by the presenter, including both CRTCs.
    scr[0].crtc=5; scr[1].crtc=6;
    shown_frame=1;
    on_flip(0,1,1,0,6,NULL);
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

int main(int argc,char** argv) {
    test_session();
    test_timing();
    assert(argc==3);
    logf_=stderr;
    const char* profile=argv[1];
    assert(card_open(profile));
    const int16_t* stereo=NULL;
    for (int cue=CARD_MOVE;cue<=CARD_ERROR;cue++) {
        size_t n=card_tone(cue,&stereo);
        assert(stereo && n>500 && n<8200);
        int peak=0;
        for (size_t i=0;i<n;++i) {
            assert(stereo[i*2]==stereo[i*2+1]);
            if (abs(stereo[i*2])>peak) peak=abs(stereo[i*2]);
        }
        assert(peak>200 && peak<30000);
    }
    assert(card_tone(0,&stereo)==0);
    FILE* cfg=fopen("data/banana/settings.conf","w");
    assert(cfg); fputs("sounds = off\n",cfg); fclose(cfg);
    assert(card_open(profile) && card_tone(CARD_SAVED,&stereo)==0);
    cfg=fopen("data/banana/settings.conf","w");
    assert(cfg); fputs("sounds = on\n",cfg); fclose(cfg);
    assert(card_open(profile));
    puts("PASS five stereo UI cues, peak levels and sounds-off preference");
    assert(!pm_fonts_open(argv[2]));
    struct play_clock c={0};
    card_start(&c,120); card_pause(&c,143);
    card_pause(&c,170); card_start(&c,200); card_pause(&c,206);
    assert(c.elapsed==29);
    assert(!card_commit(profile,0));
    assert(card_commit(profile,3600) && card_commit(profile,29));
    assert(card_tab(30,30)==0 && card_tab(185,52)==1 && card_tab(225,52)==2 && card_tab(500,30)==4 && card_tab(530,30)==5);
    assert(card_tab(621,26)==-1 && card_footer(355,452)==2);
    assert(card_footer(197,444)==1 && card_footer(501,454)==0);
    assert(card_adjust(0,1) && card_adjust(1,1) && fit_pick==FIT_STRETCH);
    assert(card_adjust(4,1) && fps_on);
    assert(card_adjust(4,0) && !fps_on);
    assert(!card_adjust(21,1));
    for (int i=6;i<21;i++) {
        struct card_row before, after;
        assert(card_get(i,0,&before));
        assert(card_adjust(i,1) && card_get(i,0,&after) && after.custom && after.index!=before.index);
        assert(card_adjust(i,0) && card_get(i,0,&after) && !after.custom && after.index==before.index);
    }
    fps_on=1;
    assert(card_adjust(4,1) && fps_on==2);
    overlay_toggle(); assert(!fps_on);
    overlay_toggle(); assert(fps_on==2);
    assert(card_adjust(4,1) && !fps_on);
    assert(card_adjust(CONTROL_FF_LIMIT,1) && ff_limit==2);
    assert(card_adjust(CONTROL_FF_LIMIT,0) && ff_limit==1);
    assert(card_adjust(4,0));
    assert(card_pin(NULL,NULL,0,0)==0);
    struct card_row r;
    assert(card_get(0,0,&r) && r.custom && !strcmp(r.value,"1.25×"));
    assert(card_get(4,0,&r) && !r.custom);
    assert(!card_get(-1,0,&r));
    assert(card_get(QUICK_SCALE,1,&r) && !r.index && !card_scale_ready());
    assert(!card_adjust(QUICK_SCALE,1));
    assert(card_adjust(0,-1) && card_scale_ready());
    assert(card_adjust(QUICK_SCALE,-1) && card_scale_mode(profile)==2);
    assert(card_adjust(QUICK_SCALE,-1) && card_scale_mode(profile)==1);
    assert(card_adjust(QUICK_SCALE,0) && card_scale_mode(profile)==0);
    assert(card_adjust(0,1) && !card_scale_ready());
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
            assert(!memcmp(image,bg,w*h*4));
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
            }
            for (int page=PAGE_VIDEO;page<=PAGE_INPUT;page++) {
                v.page=page; v.sel=page==PAGE_INPUT?3:0;
                card_quick_view(&v);
                assert(v.n==(page==PAGE_VIDEO?6:page==PAGE_SYSTEM?5:4));
                for (int idx=0;idx<v.n;idx++) assert(v.label[idx] && v.value[idx][0]);
                pm_draw(image,w,w,h,bg,&v);
                if (w==640 && l==1 && page==PAGE_INPUT) {
                    FILE* f=fopen("speed-ko.rgb","wb");
                    assert(f && fwrite(image+w*h,4,w*h,f)==(size_t)w*h);
                    fclose(f);
                }
            }
            v.page=PAGE_GRAPHICS; v.n=7; v.sel=5;
            gl_options_view(&v,l,1);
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
    puts("PASS active time, settings, touch targets, dual frame, 4 languages and both panel sizes");
}
