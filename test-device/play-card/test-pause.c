// SPDX-License-Identifier: GPL-3.0-or-later
#define main emulate
#include "peel.c"
#undef main
#include <assert.h>
#include "test-flow.h"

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
    assert(card_tab(30,30)==0 && card_tab(225,52)==1 && card_tab(500,30)==2);
    assert(card_tab(621,26)==-1 && card_footer(355,452)==2);
    assert(card_footer(197,444)==1 && card_footer(501,454)==0);
    assert(card_adjust(0,1) && card_adjust(1,1) && fit_pick==FIT_STRETCH);
    assert(card_adjust(4,1) && fps_on);
    assert(card_adjust(4,0) && !fps_on);
    assert(!card_adjust(8,1));
    fps_on=1;
    assert(card_adjust(4,1) && !fps_on);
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
            v.page=2; v.n=7; v.sel=5;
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
