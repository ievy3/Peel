// SPDX-License-Identifier: GPL-3.0-or-later
// Included by peel.c after pmenu.h and the PNG writer.
#pragma once
#include "card.h"
static struct play_clock playtime;
static const char* card_profile;
static int card_tab(double x,double y) {
    return display_tab_hit(x,y);
}
static int card_footer(double x,double y) {
    if (y<PM_FOOT_Y || y>PM_FOOT_Y+34) return 0;
    if (x>=138 && x<316) return 1; // Select
    if (x>=324 && x<480) return 2; // Y
    return 0;
}

// Keep both panels in one 400 x 480 PNG, independent of resolution and screen fit.
// Write a replacement beside the old card so a failed write leaves the old picture intact.
static int card_pin(const char* profile,const unsigned char* bg,int w,int h) {
    if (!profile || !bg || w<1 || h<1) return 0;
    const char* ext=strrchr(profile,'.');
    if (!ext || strcmp(ext,".conf")) return 0;
    char path[512],tmp[544];
    if (snprintf(path,sizeof path,"%.*s.pin.png",(int)(ext-profile),profile)>=(int)sizeof path)
        return 0;
    char* slash=strrchr(path,'/');
    if (!slash) return 0;
    *slash=0;
    if (mkdir(path,0777) && errno!=EEXIST) return 0;
    *slash='/';
    snprintf(tmp,sizeof tmp,"%s.XXXXXX",path);
    unsigned char* small=malloc(400*480*4);
    if (!small) return 0;
    for (int y=0;y<480;++y) {
        const unsigned char* row=bg+4*(size_t)w*((2*y+1)*h/960);
        for (int x=0;x<400;++x)
            memcpy(small+4*(y*400+x),row+4*((2*x+1)*w/800),4);
    }
    int fd=mkstemp(tmp);
    int ok=fd>=0 && !png_write(tmp,small,400,480) && !fsync(fd);
    if (fd>=0) {
        if (close(fd) || !ok || rename(tmp,path)) { unlink(tmp); ok=0; }
    }
    free(small);
    return ok;
}

// GL readback starts at the lower left. The pause framebuffer starts at the upper left.
static void card_preview(uint32_t* dst,int pw,int ph,const unsigned char* frame,int fw,int fh,
                         int height,int cut,int dx,int dy,int dw,int dh) {
    memset(dst,0,(size_t)pw*ph*4);
    if (!frame || height<=0 || height>fh || fw<=2*cut || dw<=0 || dh<=0 ||
        dx<0 || dy<0 || dx+dw>pw || dy+dh>ph) return;
    for (int y=0;y<dh;++y) {
        int sy=fh-1-(2*y+1)*height/(2*dh);
        const unsigned char* row=frame+4*(size_t)sy*fw;
        uint32_t* out=dst+(size_t)(dy+y)*pw+dx;
        for (int x=0;x<dw;++x) {
            int sx=cut+(2*x+1)*(fw-2*cut)/(2*dw);
            const unsigned char* p=row+4*sx;
            out[x]=((uint32_t)p[0]<<16)|(p[1]<<8)|p[2];
        }
    }
}
static int card_live(int i) {
    return i==1 ? fit_pick : i==4 ? fps_on : i==CONTROL_TILT ? (int)tilt.enabled : -1;
}
static void card_quick_view(struct pm_view* v) {
    v->n=card_count(v->page);
    struct pm_view graphics={.profile=v->profile};
    for (int i=0;i<v->n;++i) {
        int action=card_action(v->page,i);
        if(action==DISPLAY_MORE || action==DISPLAY_ADVICE) {
            v->label[i]=display_action_name(action,v->lang);
            v->help[i]=display_action_help(action,v->lang);
            v->stepper[i]=0;
            snprintf(v->value[i],sizeof v->value[i],"%s",pm_pick(v->lang,"Open","열기","打开","開啟"));
            continue;
        }
        int gfx=card_gfx_row(v->page,i);
        if(gfx>=0) {
            if(!graphics.n)gl_options_view(&graphics,v->lang,1);
            v->label[i]=graphics.label[gfx];
            v->help[i]=graphics.help[gfx];
            v->stepper[i]=graphics.stepper[gfx];
            snprintf(v->value[i],sizeof v->value[i],"%s",graphics.value[gfx]);
            continue;
        }
        if(card_mapping_row(v->page,i)) {
            v->label[i]=pm_pick(v->lang,"Button mapping","버튼 배치","按键映射","按鍵對應");
            v->help[i]=pm_pick(v->lang,"Edit this game's buttons or swap the stick and D-pad.",
                "이 게임의 버튼 배치를 바꾸거나 스틱과 십자키를 교체합니다.",
                "修改当前游戏的按键或交换摇杆和十字键。","修改目前遊戲的按鍵或交換搖桿和十字鍵。");
            v->stepper[i]=0;
            snprintf(v->value[i],sizeof v->value[i],"A");
            continue;
        }
        struct card_row row;
        int key=card_key(v->page,i);
        if (!card_get(key,v->lang,&row)) continue;
        int live=card_live(key);
        if (live>=0 && live!=row.index) {
            row.value=card_live_value(key,live,v->lang);
            row.custom=0;
        }
        v->label[i]=row.label;
        v->help[i]=row.help;
        v->stepper[i]=1;
        snprintf(v->value[i],sizeof v->value[i],"%s%s",row.custom?"* ":"",row.value);
    }
}
static int card_adjust(int i,int delta) {
    struct card_row r;
    if (!card_change(i,delta,card_live(i)) || !card_get(i,0,&r)) return 0;
    if (i==1) screen_fit_set(r.index);
    if (i==4) overlay_set(r.index);
    if (i==CONTROL_FF_LIMIT) ff_limit=r.index;
    if (i==CONTROL_TILT) tilt_enable(r.index!=0,(pad&TILT_R2)!=0);
    return 1;
}

static void play_card_cue(int cue) {card_cue(pcm,cue);}
static int pause_cursor(const struct PeelMotion* motion,uint32_t* back,uint32_t* target,int pitch,int64_t time_ms) {
    // Anchor the underline to the selected tab even during a multi-tab jump.
    int inset=motion->fromX==motion->toX?0:peel_position(14,0,time_ms-motion->start);
    int y=peel_position(motion->fromY,motion->toY,time_ms-motion->start);
    // Slide only the list on a tab change, using the existing pause buffer.
    // Repaint the unshifted last frame even if polling skipped a frame.
    if(motion->fromX!=motion->toX) {
        int delta=peel_position(pm_u(6),0,time_ms-motion->start);
        for(int j=PH+pm_u(66);j<PH+pm_u(416);++j) {
            uint32_t* dst=target+(size_t)j*pitch;
            const uint32_t* src=back+(size_t)j*PW;
            if(motion->toX>motion->fromX) {
                memcpy(dst,src,(size_t)delta*4);
                memcpy(dst+delta,src,(size_t)(PW-delta)*4);
            } else {
                memcpy(dst,src+delta,(size_t)(PW-delta)*4);
                memcpy(dst+PW-delta,src+PW-delta,(size_t)delta*4);
            }
        }
    }
    // Restore the two gutters of the bottom panel from the composited menu.
    for (int j=PH+pm_u(58);j<PH+pm_u(65);++j)
        memcpy(target+(size_t)j*pitch,back+(size_t)j*PW,(size_t)PW*4);
    for (int j=PH+pm_u(65);j<PH+pm_u(420);++j)
        memcpy(target+(size_t)j*pitch+pm_u(7),back+(size_t)j*PW+pm_u(7),(size_t)pm_u(9)*4);
    pm_px=target; pm_pitch=pitch; pm_oy=PH;
    pm_box(motion->toX+inset,60,48-2*inset,3,1,PM_ACCENT,255,0,0);
    pm_box(9,y,4,23,2,PM_ACCENT,255,0,0);
    pm_px=back; pm_pitch=PW;
    return peel_moving(motion,time_ms);
}
