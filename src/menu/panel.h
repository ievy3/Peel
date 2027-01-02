// SPDX-License-Identifier: GPL-3.0-or-later
// The library and the running game both use a 640 x 480 touch coordinate space.
#pragma once
#include "scale-readout.h"
#include "card.h"
#include "marks.h"
#include "setting-guide.h"
#include "fit-help.h"
static void card_center(double x,double y,double size,int bold,uint32_t ink,const char* text) {
    pm_text(x-pm_textw(size,bold,text)/(2*pm_X),y,size,bold,ink,text);
}

// Achievements are only offered by a core that can judge them. The row is the last one by
// number, so that the other rows keep theirs, and stands below Display & tools on the screen.
enum { PAUSE_ACH=10, PAUSE_ACH_SLOT=3 };
static int pause_slot(int page,int count,int row) {
    if(page!=PAGE_PAUSE || count!=PAUSE_ACH+1)return row;
    return row==PAUSE_ACH?PAUSE_ACH_SLOT:row>=PAUSE_ACH_SLOT?row+1:row;
}
static int pause_row(int page,int count,int slot) {
    if(page!=PAGE_PAUSE || count!=PAUSE_ACH+1)return slot;
    return slot==PAUSE_ACH_SLOT?PAUSE_ACH:slot>PAUSE_ACH_SLOT?slot-1:slot;
}
static int pause_step(int page,int count,int row,int by) {
    return pause_row(page,count,(pause_slot(page,count,row)+count+by)%count);
}

// The action menu has its own order. Shared settings use the very same
// index conversion as card_get and card_change, including Auto scale.
static inline int card_mark(int page,int row) {
    static const unsigned char actions[]={MARK_PLAY,MARK_VOLUME,MARK_SCREENS,MARK_FIT,
        MARK_FPS,MARK_FAST,MARK_SAVE,MARK_LOAD,MARK_RESTART,MARK_QUIT,MARK_TROPHY};
    if(row<0 || page<0 || page>=PAGE_DETAIL+display_advanced_count())return -1;
    if(page==PAGE_PAUSE)return row<=PAUSE_ACH ? actions[row] : -1;
    if(page==PAGE_GRAPHICS) {
        int start=CONTROL_TILT+2;
        int count=DISPLAY_MODS+1-start;
        return row<count ? peel_setting_marks[start+row] : row==count ? MARK_BACK : -1;
    }
    if(row>=card_count(page))return -1;
    if(card_key(page,row)==CARD_MENU_VOLUME)return MARK_AUDIO;
    if(card_mapping_row(page,row))return MARK_MAPPING;
    if(card_action(page,row)==DISPLAY_ADVICE)return MARK_ADVICE;
    if(card_action(page,row)==DISPLAY_MORE)return MARK_SLIDERS;
    int gfx=card_gfx_row(page,row);
    if(gfx>=0)return peel_setting_marks[DISPLAY_GRAPHICS_FIRST+gfx];
    int option=card_option_index(card_key(page,row));
    return option<0 ? MARK_AUTO : peel_setting_marks[option];
}

// The game takes these over as soon as it resumes. Every other row waits for the next launch.
static int card_row_live(int page,int row) {
    const int key=card_key(page,row);
    return (page==PAGE_QUICK && (key==1 || key==4)) ||
           (page==PAGE_INPUT && key>=CONTROL_FF_LIMIT && key!=CONTROL_FF_AUDIO);
}
// Keep hit targets, icons and the animated selection bar in the same coordinates.
static int card_row_y(int page,int count,int i) {
    if(card_section(page)>0)return 106+i*(count==6?43:count==5?51:62);
    return pm_row_y(count,pause_slot(page,count,i));
}
static int card_row_h(int page,int count,int i) {
    if(card_section(page)>0)return count==6?38:count==5?45:55;
    return pm_row_h(count,pause_slot(page,count,i));
}
static int card_hit(int page,double x,double y,int count,int *side) {
    if(x<PM_ROW_X || x>=PM_ROW_X+PM_ROW_W)return -1;
    for(int i=0;i<count;i++) {
        double top=card_row_y(page,count,i);
        if(y>=top && y<top+card_row_h(page,count,i)) {
            *side=x<PM_STEP_SPLIT?-1:1;
            return i;
        }
    }
    return -1;
}
static int card_section_hit(int page,double x,double y) {
    if(!display_has_pager(card_section(page)) || y<68 || y>=100 || x<20 || x>=620)return -1;
    return card_next_advanced(page,1);
}

// These open the tools tabs. The third pause action is no longer a brightness stepper.
static int card_tools_row(int page,int row) { return page==PAGE_PAUSE && (row==2 || row==PAUSE_ACH); }
static void card_divider(int y) {
    pm_box(69,y,529,1,0,pm_light?0xe8e4df:0x34353e,255,0,0);
}
static void pm_draw_shortcuts(int l) {
    static const struct { const char *keys,*text[4]; } list[]={
        {"F",{"Open or close this menu","이 메뉴 열기·닫기","打开或关闭此菜单","開啟或關閉此選單"}},
        {"F + START",{"Quit the game","게임 끝내기","退出游戏","結束遊戲"}},
        {"F + R1",{"Save to the selected slot","선택한 슬롯에 바로 저장","保存到所选存档位","儲存到所選存檔位"}},
        {"F + L1",{"Load the selected slot","선택한 슬롯 바로 불러오기","读取所选存档位","讀取所選存檔位"}},
        {"F + SELECT",{"Screenshot","화면 저장","截图","截圖"}},
        {"F + R2",{"Fast-forward on or off","빨리 감기 켜고 끄기","开关快进","開關快轉"}},
        {"F + Y",{"FPS counter on or off","FPS 표시 켜고 끄기","开关帧率显示","開關幀率顯示"}},
        {"F + L3",{"Next top screen fit","상단 화면 맞춤 바꾸기","切换上屏显示方式","切換上螢幕顯示方式"}},
#ifndef PEEL_NO_RECORDING
        {"F + R3",{"Start or stop recording, once allowed in Media","녹화 시작·중지 (미디어에서 허용한 뒤)","开始或停止录制（需先在媒体中允许）","開始或停止錄影（需先在媒體中允許）"}},
#endif
        {"F + L2",{"Next camera image","다음 카메라 이미지","下一张相机图片","下一張相機圖片"}},
        {"F + B",{"Next amiibo","다음 amiibo","下一个 amiibo","下一個 amiibo"}},
        {"L / R",{"Menu tabs. L2 / R2 turns Advanced pages, X resets a row.","메뉴 탭 이동. L2/R2는 고급 설정 쪽 넘김, X는 초기화",
            "切换菜单页。L2/R2 翻高级设置，X 重置","切換選單頁。L2/R2 翻進階設定，X 重設"}},
    };
    const int n=sizeof list/sizeof list[0];
    pm_oy=0;
    pm_text(28,18,17,1,PM_ACCENT,pm_pick(l,"Shortcuts","단축키","快捷键","快速鍵"));
    pm_box(24,50,592,n*34+12,16,PM_PANEL,245,0xFFFFFF,20);
    for(int i=0;i<n;i++) {
        const int y=73+34*i;
        if(i)pm_box(44,y-17,552,1,0,pm_light?0xe8e4df:0x34353e,255,0,0);
        pm_row_text(48,y,0,16,1,PM_ACCENT,list[i].keys);
        char text[256];
        snprintf(text,sizeof text,"%s",list[i].text[l]);
        const int size=pm_textw(16,0,text)>pm_u(412)?14:16;
        pm_fit(text,size,0,412);
        pm_row_text(184,y,0,size,0,PM_INK,text);
    }
}
static void pm_draw_bottom(const struct pm_view* v,int ph) {
    pm_oy=ph;
    // Keep game colors out of the gaps between controls on the touch panel.
    pm_box(0,0,640,480,0,PM_HERO,255,0,0);
    const int l=v->lang;
    int active=card_tab_id(v->page),section=card_section(v->page);
    pm_box(20,12,600,44,13,pm_light?0xffffff:0x202128,255,0,0);
    for (int i=0;i<DISPLAY_TABS;++i) {
        int x=20+DISPLAY_TAB_WIDTH*i;
        if (i==active) pm_box(x+2,15,DISPLAY_TAB_WIDTH-4,38,10,pm_light?0xffdfbd:0x523522,255,0,0);
        uint32_t ink=i==active?PM_ACCENT:PM_DIM;
        if (i && (i!=PAGE_VIDEO || card_fallback()==PAGE_PAUSE) && !v->profile) ink=pm_light?0x858585:0x797981;
        const char* title=i?display_tab_title(i-1,l):pm_pick(l,"Pause","일시정지","暂停","暫停");
        pm_row_text(x+DISPLAY_TAB_WIDTH/2,34,1,15,1,ink,title);
    }
    if(section>0) {
        char caption[96];
        snprintf(caption,sizeof caption,"%s    %d / %d",display_action_name(DISPLAY_MORE,l),section,display_advanced_count());
        pm_box(20,68,600,32,9,PM_PANEL,255,0,0);
        if(display_has_pager(section)) {pm_arrow(48,84,5,0,PM_DIM);pm_arrow(592,84,5,1,PM_DIM);}
        pm_row_text(320,84,1,15,1,PM_INK,caption);
        if(display_has_pager(section)) {
            pm_row_text(69,84,0,15,1,PM_DIM,"L2");
            pm_row_text(570,84,2,15,1,PM_DIM,"R2");
        }
    }
    // Separate resume, live controls, save slots and quit without moving hit targets.
    for(int first=0;first<v->n;) {
        int end=first+1;
        for(;end<v->n;++end) {
            int row=pause_row(v->page,v->n,end);
            if(v->page==PAGE_PAUSE && (row==1 || row==6 || row==8))break;
            if(card_action(v->page,end) && !card_action(v->page,end-1))break;
        }
        int last=pause_row(v->page,v->n,end-1);
        int top=card_row_y(v->page,v->n,pause_row(v->page,v->n,first));
        int bottom=card_row_y(v->page,v->n,last)+card_row_h(v->page,v->n,last);
        pm_box(PM_ROW_X,top,PM_ROW_W,bottom-top,13,PM_PANEL,255,0,0);
        for(int j=first+1;j<end;++j)
            card_divider(card_row_y(v->page,v->n,pause_row(v->page,v->n,j))-3);
        first=end;
    }
    for (int i=0;i<v->n;++i) {
        double y=card_row_y(v->page,v->n,i), h=card_row_h(v->page,v->n,i);
        int on=i==v->sel;
        if(on) pm_box(PM_ROW_X,y,PM_ROW_W,h,12,PM_ACCENT,255,0,0);
        const int relaunch=v->page>0?v->relaunch[i]:ROW_NOW, blocked=v->page>0?v->blocked[i]:0;
        uint32_t ink=on?(pm_light?0xffffff:0x1B1410):blocked?PM_DIM:PM_INK, dim=pm_light?(on?0xffebd6:PM_DIM):(on?0x392A18:0xCEC9C2);
        y+=(h-44)/2;
        peel_mark(pm_px+(size_t)(pm_oy+pm_u(y+11))*pm_pitch+pm_u(36),pm_pitch,
                  pm_u(21),card_mark(v->page,i),on?ink:PM_DIM);
        // Keep the scope, time and arrows clear even with longer translations.
        int width=v->page==PAGE_GRAPHICS && i<v->n-1 ? 228 :
                  v->page==PAGE_PAUSE && !i ? 179 : v->stepper[i] ? (relaunch ? 308 : 319) : 525;
        char label[256];
        snprintf(label,sizeof label,"%.248s",v->label[i]?v->label[i]:"");
        int font=pm_textw(PEEL_ROW,on,label)>pm_u(width)?16:PEEL_ROW;
        pm_fit(label,font,on,width);
        pm_row_text(69,y+22,0,font,on,ink,label);
        if(relaunch)
            peel_mark(pm_px+(size_t)(pm_oy+pm_u(y+15))*pm_pitch+pm_u(383),pm_pitch,pm_u(14),MARK_RESTART,
                      on?ink:relaunch==ROW_CHANGED?PM_ACCENT:pm_light?0xc4beb6:0x5b5c66);
        if (v->stepper[i]) {
            char value[96];
            snprintf(value,sizeof value,"%s",v->value[i]);
            int valueSize=pm_textw(PEEL_BODY,0,value)>pm_u(160)?PEEL_HINT:PEEL_BODY;
            pm_fit(value,valueSize,0,160);
            pm_arrow(411,y+22,5,0,on?dim:PM_DIM);
            pm_row_text(504,y+22,1,valueSize,0,ink,value);
            pm_arrow(591,y+22,5,1,on?dim:PM_DIM);
        } else if(card_action(v->page,i) || card_tools_row(v->page,i)) {
            pm_row_text(504,y+22,1,17,0,on?ink:PM_DIM,v->value[i]);
            pm_arrow(591,y+22,5,1,on?dim:PM_DIM);
        } else if (!v->page && i==8 && v->changed) {
            char pending[64];
            snprintf(pending,sizeof pending,pm_pick(l,"Applies %d changed","변경 %d개 적용","应用 %d 项更改","套用 %d 項變更"),v->changed);
            pm_row_text(598,y+22,2,16,1,on?ink:PM_ACCENT,pending);
        } else if (!v->page && i==0) {
            if (v->scale_mode) {
                unsigned status=v->scale_status;
                pm_row_text(365,y+22,2,16,1,dim,v->played);
                char text[80];
                if (!(status&1) || (status&16))
                    snprintf(text,sizeof text,"%s",pm_pick(l,"Auto unavailable","자동 배율 미지원","自动不可用","自動不可用"));
                else snprintf(text,sizeof text,"%s  %s / %s",pm_pick(l,"Auto","자동","自动","自動"),
                              scale_label(status,0),scale_label(status,1));
                pm_row_text(598,y+22,2,16,1,dim,text);
            } else if (!v->trial) pm_row_text(598,y+22,2,16,1,dim,v->played);
            else {
                pm_row_text(365,y+22,2,16,1,dim,v->played);
                pm_box(387,y+4,222,36,10,PM_HERO,255,0,0);
                pm_row_text(498,y+22,1,15,1,PM_ACCENT,v->trial==TR_DONE+1?
                    pm_pick(l,"Test complete","측정 완료","测试完成","測試完成"):v->trial==TR_INTERRUPTED+1?
                    pm_pick(l,"L2   Retry 180 s","L2   180초 다시 측정","L2   重测 180 秒","L2   重測 180 秒"):
                    pm_pick(l,"L2   Test 180 s","L2   180초 측정","L2   测试 180 秒","L2   測試 180 秒"));
            }
        }
        if (v->page==PAGE_GRAPHICS && i<v->n-1)
            pm_row_text(387,y+22,2,13,0,dim,(i==v->n-2 || (i==v->n-3 && v->profile))?pm_pick(l,"This game","이 게임","本游戏","本遊戲"):
                         pm_pick(l,"All games","전체 게임","所有游戏","所有遊戲"));
    }
    int gfx=card_gfx_row(v->page,v->sel);
    int global_gfx=gfx>=0 && gfx<5;
    int action=card_action(v->page,v->sel);
    int tools=card_tools_row(v->page,v->sel);
    int opens=action==DISPLAY_ADVICE || action==DISPLAY_MORE;
    if (v->page>0 && v->page!=PAGE_GRAPHICS) {
        const int live=card_row_live(v->page,v->sel);
        pm_box(20,366,600,57,12,PM_PANEL,255,0,0);
        const int menu_volume=card_key(v->page,v->sel)==CARD_MENU_VOLUME;
        pm_row_text(38,379,0,15,1,PM_ACCENT,opens?display_action_name(action,l):v->relaunch[v->sel]==ROW_CHANGED?global_gfx?
            pm_pick(l,"All games  ·  Changed, restart","전체 게임  ·  변경됨, 다시 실행하면 적용","所有游戏  ·  已更改，重启后生效","所有遊戲  ·  已變更，重啟後生效"):
            pm_pick(l,"Changed  ·  Restart to apply","변경됨  ·  다시 실행하면 적용","已更改  ·  重启后生效","已變更  ·  重啟後生效"):global_gfx?
            pm_pick(l,"All games  ·  Next launch","전체 게임  ·  다음 실행 시 적용","所有游戏  ·  下次启动","所有遊戲  ·  下次啟動"):menu_volume?
            pm_pick(l,"All games  ·  Applies now","전체 게임  ·  즉시 적용","所有游戏  ·  立即生效","所有遊戲  ·  立即生效"):live?
            pm_pick(l,"This game  ·  Applies now","이 게임  ·  즉시 적용","本游戏  ·  立即生效","本遊戲  ·  立即生效"):
            pm_pick(l,"This game  ·  Next launch","이 게임  ·  다음 실행 시 적용","本游戏  ·  下次启动","本遊戲  ·  下次啟動"));
        const char* guide=setting_guide(card_mark(v->page,v->sel),l);
        if(v->blocked[v->sel]) pm_row_text(600,379,2,15,1,PM_DIM,setting_block_text(v->blocked[v->sel],l));
        else if(guide) pm_row_text(600,379,2,15,1,pm_light?0x00654f:0x79dfc2,guide);
        else if(!opens && !menu_volume && gfx<0)pm_row_text(600,379,2,14,0,PM_DIM,pm_pick(l,"* Override","* 게임별 지정","* 游戏设置","* 遊戲設定"));
        const char *detail=v->help[v->sel]?v->help[v->sel]:"";
        if(pm_textw(15,0,detail)<=pm_u(560)) pm_text(38,395,15,0,PM_INK,detail);
        else if(pm_textw(14,0,detail)<=pm_u(560)) pm_text(38,395,14,0,PM_INK,detail);
        else pm_para(38,388,560,14,17,2,PM_INK,detail);
    }
    pm_chip(20,PM_FOOT_Y,"B",pm_pick(l,"Back","뒤로","返回","返回"),0);
    if (!v->page && (v->sel==6 || v->sel==7))
        pm_row_text(218,PM_FOOT_Y+17,1,15,1,PM_DIM,pm_pick(l,"←  Slot  →","←  슬롯  →","←  位置  →","←  位置  →"));
    else if (v->page>0 && v->profile && v->changed) {
        char restart[48];
        snprintf(restart,sizeof restart,pm_pick(l,"Restart (%d)","다시 실행 (%d)","重启 (%d)","重啟 (%d)"),v->changed);
        pm_chip(144,PM_FOOT_Y,"Y",restart,0);
    }
    else pm_chip(144,PM_FOOT_Y,"SELECT",v->shortcuts?pm_pick(l,"Scene","장면","画面","畫面"):
                                                   v->details?pm_pick(l,"Shortcuts","단축키","快捷键","快速鍵"):
                                                   pm_pick(l,"Info","정보","详情","詳情"),0);
    if (v->notice) pm_row_text(402,PM_FOOT_Y+17,1,15,1,PM_ACCENT,v->notice);
    else if (v->page==PAGE_GRAPHICS && v->profile && (v->sel==v->n-3 || v->sel==v->n-4))
        pm_chip(328,PM_FOOT_Y,"X",pm_pick(l,"Use global","전체값 복원","使用全局","使用全域"),0);
    else if (v->page==PAGE_GRAPHICS) pm_row_text(402,PM_FOOT_Y+17,1,14,0,PM_DIM,pm_pick(l,"Next launch","다음 실행 시 적용","下次启动","下次啟動"));
    else if (v->profile && v->page==PAGE_SYSTEM && card_key(v->page,v->sel)==CARD_MENU_VOLUME)
        pm_chip(328,PM_FOOT_Y,"X",pm_pick(l,"Default 75%","기본 75%","默认 75%","預設 75%"),0);
    else if(global_gfx || gfx==DISPLAY_MODS-DISPLAY_GRAPHICS_FIRST)
        pm_row_text(402,PM_FOOT_Y+17,1,14,0,PM_DIM,pm_pick(l,"Next launch","다음 실행 시 적용","下次启动","下次啟動"));
    else if (!opens && v->profile && !card_mapping_row(v->page,v->sel)) pm_chip(328,PM_FOOT_Y,v->page>0?"X":"Y",card_key(v->page,v->sel)==QUICK_SCALE?
        pm_pick(l,"Fixed","고정 배율","固定","固定"):v->page>0?
        pm_pick(l,"Reset","초기화","重置","重設"):
        pm_pick(l,"Pin scene","장면 기록","记录画面","記錄畫面"),0);
    pm_chip(620,PM_FOOT_Y,"A",(opens || tools)?pm_pick(l,"Open","열기","打开","開啟"):v->stepper[v->sel] && (v->page || v->sel<6)?
        pm_pick(l,"Change","변경","更改","變更"):pm_pick(l,"OK","확인","确定","確定"),1);
}

static void card_advice_panel(int lang) {
    struct card_report r=card_advice(lang);
    pm_oy=PH;
    pm_box(0,0,640,480,0,PM_HERO,255,0,0);
    pm_text(28,24,22,1,PM_ACCENT,display_action_name(DISPLAY_ADVICE,lang));
    pm_rtext(610,28,15,0,PM_DIM,pm_pick(lang,"Last session","지난 측정","上次测量","上次測量"));
    pm_box(20,76,600,209,16,PM_PANEL,255,0,0);
    pm_para(40,r.setting?99:148,554,19,26,3,PM_INK,r.summary);
    if(r.setting) {
        char change[128];
        snprintf(change,sizeof change,"%s   →   %s",r.before,r.after);
        pm_text(40,190,16,0,PM_DIM,r.setting);
        pm_text(40,224,21,1,PM_ACCENT,change);
    }
    pm_para(30,314,574,17,24,3,PM_INK,pm_pick(lang,
        "For tests, apply or undo, quit the game and open F → Y in the library.",
        "시험하거나 적용하려면 게임을 종료한 뒤 게임 목록에서 F → Y를 누르세요. 적용 취소도 가능합니다.",
        "测试、应用或撤销设置，请退出后在游戏库按 F → Y。",
        "測試、套用或復原設定，請退出後在遊戲庫按 F → Y。"));
    pm_chip(20,PM_FOOT_Y,"B",pm_pick(lang,"Back","뒤로","返回","返回"),0);
    pm_oy=0;
}

// A small top-screen legend while adjusting the fit. Never part of the pinned frame.
static void fit_caption(int mode,int lang) {
    int old=pm_oy;
    pm_oy=0;
    const char *help=fit_help(mode,lang);
    double w=pm_textw(15,1,help)/pm_X+39, left=(640-w)/2;
    pm_box(left,10,w,32,12,0x17191e,237,0,0);
    pm_box(left+13,20,4,12,2,0xff9b45,255,0,0);
    pm_text(left+26,17,15,1,0xffffff,help);
    pm_oy=old;
}
