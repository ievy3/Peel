// SPDX-License-Identifier: GPL-3.0-or-later
// A single pause row opens related controls. Keep the parent tabs intact.
#pragma once
#include "room-control.h"
#define TXT(en,ko,cn,tw) pm_pick(lang,en,ko,cn,tw)
struct tool_view {
    int page,row,error;
    double next;
};
static const char *tool_title(int lang,int page) {
    if(page==4) return TXT("Achievements","업적","成就","成就");
    if(page==3) return TXT("Media","미디어","媒体","媒體");
    if(page==2) return TXT("Local wireless","근거리 통신","本地联机","本機連線");
    return TXT("Display","화면","显示","顯示");
}
static int tool_count(int page) { return page==2?(room_active() || lobby.state<0?1:6):4; }
// The Achievements tab is only there when this build and this core can judge achievements.
static int tool_pages(void) { return ach_ready()?4:3; }

static void tool_row(int y,int selected,const char *name,const char *value) {
    pm_box(22,y,596,49,11,selected?PM_PANEL:PM_HERO,255,0,0);
    if(selected) pm_box(24,y+10,5,29,2,PM_ACCENT,255,0,0);
    pm_row_text(44,y+24,0,18,selected,PM_INK,name);
    pm_row_text(596,y+24,2,18,1,selected?PM_ACCENT:PM_DIM,value);
}

static void tool_display(struct tool_view *t,int lang) {
    const char *labels[]={
        TXT("Top brightness","상단 밝기","上屏亮度","上螢幕亮度"),
        TXT("Bottom brightness","하단 밝기","下屏亮度","下螢幕亮度"),
        TXT("Top image position","상단 화면 위치","上屏画面位置","上螢幕畫面位置"),
        TXT("Border image","여백 배경","边框背景","邊框背景")};
    int a=light_change(0,0),b=light_change(1,0);
    char values[2][24]={"-","-"};
    if(a>=0) snprintf(values[0],24,"<   %d%%   >",a);
    if(b>=0) snprintf(values[1],24,"<   %d%%   >",b);
    const char *position=top_edge?TXT("Top","위쪽","顶部","頂部"):TXT("Center","가운데","居中","置中");
    const char *art=!top_art?TXT("Off","끔","关","關"):art_fb?"PNG":
        TXT("Next launch","다음 실행","下次启动","下次啟動");
    for(int i=0;i<4;i++) tool_row(68+55*i,t->row==i,labels[i],i<2?values[i]:i==2?position:art);
    const char *help=t->row<2?
        TXT("Adjust this panel for this session. Exit the game to restore its previous brightness.",
            "이 화면의 밝기만 바꿉니다. 게임을 종료하면 원래 밝기로 돌아갑니다.",
            "只调整此屏幕的亮度。退出游戏后恢复原亮度。","只調整此螢幕的亮度。退出遊戲後恢復原亮度。"):
        t->row==2?TXT("Move the picture up without changing its shape. Only visible when there is space above it.",
            "화면 비율을 유지하며 위로 붙입니다. 위쪽 여백이 있을 때만 차이가 보입니다.",
            "有上下留白时可将画面上移，比例保持不变。","有上下留白時可將畫面上移，比例保持不變。"):
        TXT("Use /data/peel/background.png in the top screen margins. Enable and relaunch the game.",
            "상단 여백에 /data/peel/background.png 를 표시합니다. 켠 뒤 게임을 다시 실행하세요.",
            "使用 /data/peel/background.png 填充上屏留白。开启后重启游戏。","使用 /data/peel/background.png 填滿上螢幕留白。開啟後重啟遊戲。");
    if(t->error==1) help=TXT("Cannot change brightness.","밝기를 변경할 수 없습니다.","无法更改亮度。","無法變更亮度。");
    if(t->error==2) help=TXT("Cannot save settings.","설정을 저장할 수 없습니다.","无法保存设置。","無法儲存設定。");
    if(t->error==3) help=TXT("Check /data/peel/background.png (up to 2 MP, 8 MiB).",
        "/data/peel/background.png 를 확인하세요. 최대 2백만 화소, 8 MiB입니다.",
        "请检查 /data/peel/background.png（最多 200 万像素，8 MiB）。","請檢查 /data/peel/background.png（最多 200 萬像素，8 MiB）。");
    pm_box(22,305,596,114,12,PM_PANEL,255,0,0);
    pm_para(42,320,556,17,26,3,t->error?PM_ACCENT:PM_DIM,help);
}

#include "room-menu.h"
#include "media-menu.h"
#include "ach-menu.h"
static void tools_draw(struct tool_view *t,int lang) {
    pm_oy=pm_H/2;
    pm_box(0,0,640,480,0,PM_HERO,255,0,0);
    int n=tool_pages();
    for(int i=1;i<=n;i++) {
        int mid=640*(2*i-1)/(2*n);
        pm_row_text(mid,29,1,19,1,i==t->page?PM_ACCENT:PM_DIM,tool_title(lang,i));
        if(i==t->page) pm_box(mid-50,51,100,3,1,PM_ACCENT,255,0,0);
    }
    if(t->page==1) tool_display(t,lang);
    if(t->page==2) room_draw(t,lang);
    if(t->page==3) media_draw(t,lang);
    if(t->page==ACH_PAGE) ach_menu_draw(t,lang);
    pm_row_text(28,451,0,16,1,PM_INK,TXT("B  Back","B  뒤로","B  返回","B  返回"));
    if(t->page==2 && lobby.field)
        pm_row_text(612,451,2,16,1,PM_DIM,TXT("A  Type","A  입력","A  输入","A  輸入"));
    else if(t->page==2) {
        if(rooms_ready() && !room_active() && !scanning) {
            pm_row_text(238,451,1,16,1,PM_DIM,TXT("Y  Disable wireless","Y  통신 끄기","Y  关闭联机","Y  關閉連線"));
            pm_row_text(612,451,2,16,1,PM_DIM,TXT("X  Scan     L/R  Tabs     A  Select","X  검색     L/R  탭     A  선택","X  搜索     L/R  切换     A  选择","X  搜尋     L/R  切換     A  選擇"));
        } else pm_row_text(612,451,2,16,1,PM_DIM,TXT("L/R  Tabs     A  Select","L/R  탭     A  선택","L/R  切换     A  选择","L/R  切換     A  選擇"));
    }
    else if(t->page==ACH_PAGE)
        pm_row_text(612,451,2,16,1,PM_DIM,TXT("L/R  Tabs     < >  Page","L/R  탭     좌우  쪽 넘김","L/R  切换     左右  翻页","L/R  切換     左右  翻頁"));
    else pm_row_text(612,451,2,16,1,PM_DIM,TXT("L/R  Tabs     < >  Change     A  Select","L/R  탭     좌우  변경     A  선택","L/R  切换     左右  更改     A  选择","L/R  切換     左右  變更     A  選擇"));
    pm_oy=0;
}

static int tools_event(struct tool_view *t,unsigned down,int x,int y) {
    int n=tool_pages(),count=tool_count(t->page);
    t->error=0;
    if(t->page==2 && lobby.field) { room_type(down,x,y);return 0; }
    if(t->page==2 && rooms_supported() && !scanning && !room_active() &&
       ((lobby.state<0 && ((down&256) || (x>=22 && x<618 && y>=68 && y<117))) ||
        (lobby.state>=0 && ((down&2) || (y>=430 && x>=165 && x<318))))) {
        if(!rooms_toggle()) { lobby.problem=5;return 0; }
        room_close();
        lobby.problem=lobby.found=t->row=0;
        room_refresh();
        return 0;
    }
    if(t->page==2 && (down&512) && rooms_ready() && !room_active()) {
        t->row=3;lobby.found=0;room_action(t,down);return 0;
    }
    if((down&1) || (y>=430 && x<165)) { t->page=0; return 0; }
    if((down&3072) || (y>=0 && y<58 && x>=0 && x<640)) {
        t->page=(down&3072)?1+(t->page-1+((down&2048)?1:n-1))%n:1+x*n/640;
        t->row=0; t->next=0;
        if(t->page==2) room_refresh();
        return 0;
    }
    if(t->page==ACH_PAGE) return ach_menu_event(t,down,x,y);
    if(down&48) { t->row=(t->row+((down&32)?1:count-1))%count; return 0; }
    if(x>=22 && x<618 && y>=68 && y<68+55*count && (y-68)%55<49) {
        t->row=(y-68)/55;
        if(t->page==1 && t->row<2 && x<450) return 0;
        if(t->page==2 && t->row==3 && lobby.found>0)
            down|=x<280?64:x>545?128:256;
        else down|=t->page==1 && x>=450 && x<527?64:256;
    }
    if(!(down&(256|64|128))) return 0;
    if(t->page==3) return media_action(t->row,down);
    if(t->page==2) { room_action(t,down); return 0; }
    int dir=down&64?-1:1;
    if(t->row<2) {
        if(light_change(t->row,dir)<0) t->error=1;
    } else if(t->row==2) {
        if(!layout_save(!top_edge,top_art)) t->error=2;
    } else {
        if(!top_art && !art_fb) {
            unsigned char *data=art_decode();
            if(!data) { t->error=3;return 0; }
            free(data);
        }
        if(!layout_save(top_edge,!top_art)) t->error=2;
    }
    return 0;
}
#undef TXT
