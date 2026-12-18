// SPDX-License-Identifier: GPL-3.0-or-later
// A single pause row opens related controls. Keep the parent tabs intact.
#pragma once
#include "room-control.h"
#define TXT(en,ko,cn,tw) pm_pick(lang,en,ko,cn,tw)
struct tool_view {
    int page,row,error,blocked;
    double next;
};
static const char *tool_title(int lang,int page) {
    if(page==3) return TXT("Media","미디어","媒体","媒體");
    if(page==2) return TXT("Local wireless","근거리 통신","本地联机","本機連線");
    return TXT("Display","화면","显示","顯示");
}
static int tool_count(int page) { return page==2?(room_active() || lobby.state<0?1:6):4; }
static int tool_pages(void) { return 3; }

static void tool_text(int x,int y,int align,int width,int size,int bold,uint32_t ink,const char *text) {
    char buf[256];
    snprintf(buf,sizeof buf,"%.248s",text);
    while(size>15 && pm_textw(size,bold,buf)>pm_u(width)) --size;
    pm_fit(buf,size,bold,width);
    pm_row_text(x,y,align,size,bold,ink,buf);
}
static void tool_icon(int x,int y,int icon,uint32_t ink) {
    peel_mark(pm_px+(size_t)(pm_oy+pm_u(y-11))*pm_pitch+pm_u(x),pm_pitch,pm_u(22),icon,ink);
}
static void tool_row(int y,int selected,int icon,const char *name,const char *value,int arrows,int disabled) {
    uint32_t ink=selected?(pm_light?0xffffff:0x1B1410):disabled?PM_DIM:PM_INK;
    uint32_t detail=selected?ink:disabled?PM_DIM:PM_ACCENT;
    pm_box(20,y,600,48,12,selected?PM_ACCENT:(pm_light?PM_PANEL:0x25272E),255,0,0);
    if(selected) pm_box(9,y+12,4,24,2,PM_ACCENT,255,0,0);
    tool_icon(36,y+24,icon,selected?ink:PM_DIM);
    tool_text(69,y+24,0,arrows==2?212:310,18,selected,ink,name);
    if(arrows) {
        int left=arrows==2?297:432;
        pm_arrow(left,y+24,5,0,detail);
        pm_arrow(593,y+24,5,1,detail);
        tool_text((left+593)/2,y+24,1,593-left-28,17,1,detail,value);
    } else {
        tool_text(594,y+24,2,205,17,1,detail,value);
    }
}
static void tool_help(const char *caption,const char *help,int alert) {
    pm_box(20,296,600,126,12,PM_PANEL,255,0,0);
    tool_icon(38,318,alert?MARK_LOCK:MARK_INFO,PM_ACCENT);
    tool_text(70,318,0,520,17,1,PM_ACCENT,caption);
    pm_para(39,339,562,17,25,3,PM_INK,help);
}

static void tool_display(struct tool_view *t,int lang) {
    const char *labels[]={
        TXT("Top brightness","상단 밝기","上屏亮度","上螢幕亮度"),
        TXT("Bottom brightness","하단 밝기","下屏亮度","下螢幕亮度"),
        TXT("Top image position","상단 화면 위치","上屏画面位置","上螢幕畫面位置"),
        TXT("Border image","여백 배경","边框背景","邊框背景")};
    int a=light_change(0,0),b=light_change(1,0);
    char values[2][24]={"-","-"};
    if(a>=0) snprintf(values[0],24,"%d%%",a);
    if(b>=0) snprintf(values[1],24,"%d%%",b);
    const char *position=top_edge?TXT("Top","위쪽","顶部","頂部"):TXT("Center","가운데","居中","置中");
    const char *art=!top_art?TXT("Off","끔","关","關"):art_fb?"PNG":
        TXT("Next launch","다음 실행","下次启动","下次啟動");
    const int icons[]={MARK_TOP_LIGHT,MARK_BOTTOM_LIGHT,MARK_ALIGN_TOP,MARK_WALLPAPER};
    for(int i=0;i<4;i++) {
        int missing=i<2 && (i?b:a)<0;
        tool_row(68+55*i,t->row==i,icons[i],labels[i],
            missing?TXT("Unavailable","사용 불가","不可用","無法使用"):i<2?values[i]:i==2?position:art,!missing,missing);
    }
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
    const char *caption=t->error?TXT("Check setting","설정 확인","检查设置","檢查設定"):
        t->row<2?TXT("This session","이번 실행에만 적용","仅本次游戏","限本次遊戲"):
        t->row==2?TXT("Keep aspect ratio","화면 비율 유지","保持比例","保持比例"):
        TXT("Requires a restart","게임 재실행 필요","需重启游戏","需重新啟動遊戲");
    tool_help(caption,help,t->error);
}

#include "room-menu.h"
#include "media-menu.h"
// Use the same cells for captions and taps. Room fields have a separate key strip.
static int tool_footer(struct tool_view *t,int lang,int touch) {
    int typing=t->page==2 && lobby.field;
    int search=t->page==2 && !typing && rooms_ready() && !room_active() && !scanning;
    const char *keys[]={"B","Y","X","L/R","A"};
    const char *labels[]={TXT("Back","뒤로","返回","返回"),TXT("Disable","통신 끄기","关闭联机","關閉連線"),
        TXT("Scan","검색","搜索","搜尋"),TXT("Tabs","탭","切换","切換"),
        typing?TXT("Type","입력","输入","輸入"):t->page==1 || (t->page==3 && !t->row)?
        TXT("Change","변경","更改","變更"):TXT("Select","선택","选择","選擇")};
    const int events[]={1,2,512,2048,256};
    int x[]={20,126,271,381,620};
    if(!search)x[3]=256;
    for(int i=0;i<5;i++) {
        if((!search && (i==1 || i==2)) || (typing && i==3))continue;
        if(i==4 && t->blocked)continue;
        if(touch<0)pm_chip(x[i],PM_FOOT_Y,keys[i],labels[i],i==4);
        else {
            const int start[]={0,120,265,375,495},end[]={120,265,375,495,640};
            int left=search?start[i]:i==3?235:start[i];
            int right=search?end[i]:i==0?165:i==3?410:end[i];
            if(touch>=left && touch<right)return events[i];
        }
    }
    return 0;
}
static void tools_draw(struct tool_view *t,int lang) {
    pm_oy=pm_H/2;
    pm_box(0,0,640,480,0,PM_HERO,255,0,0);
    pm_box(20,12,600,44,13,pm_light?0xffffff:0x202128,255,0,0);
    for(int i=1;i<=tool_pages();i++) {
        int x=20+200*(i-1);
        if(i==t->page) {
            pm_box(x+2,15,196,38,10,pm_light?0xffdfbd:0x523522,255,0,0);
            pm_box(x+76,60,48,3,1,PM_ACCENT,255,0,0);
        }
        tool_text(x+100,34,1,188,17,1,i==t->page?PM_ACCENT:PM_INK,tool_title(lang,i));
    }
    t->blocked=t->page==2 && !lobby.field && (scanning || !rooms_supported());
    if(t->page==1) tool_display(t,lang);
    if(t->page==2) room_draw(t,lang);
    if(t->page==3) media_draw(t,lang);
    tool_footer(t,lang,-1);
    pm_oy=0;
}

static int tools_event(struct tool_view *t,unsigned down,int x,int y) {
    int n=tool_pages(),count=tool_count(t->page);
    t->error=0;
    if(y>=430 && y<470 && x>=0) {
        down|=tool_footer(t,0,x);
        x=y=-1;
    }
    if(t->page==2 && lobby.field) { room_type(down,x,y);return 0; }
    if(t->page==2 && rooms_supported() && !scanning && !room_active() &&
       ((lobby.state<0 && ((down&256) || (x>=20 && x<620 && y>=68 && y<116))) ||
        (lobby.state>=0 && (down&2)))) {
        if(!rooms_toggle()) { lobby.problem=5;return 0; }
        room_close();
        lobby.problem=lobby.found=t->row=0;
        room_refresh();
        return 0;
    }
    if(t->page==2 && (down&512) && rooms_ready() && !room_active()) {
        t->row=3;lobby.found=0;room_action(t,down);return 0;
    }
    if(down&1) { t->page=0; return 0; }
    if((down&3072) || (y>=10 && y<58 && x>=20 && x<620)) {
        t->page=(down&3072)?1+(t->page-1+((down&2048)?1:n-1))%n:1+(x-20)/200;
        t->row=0; t->next=0;
        if(t->page==2) room_refresh();
        return 0;
    }
    if(down&48) { t->row=(t->row+((down&32)?1:count-1))%count; return 0; }
    if(x>=20 && x<620 && y>=68 && y<68+55*count && (y-68)%55<48) {
        t->row=(y-68)/55;
        if(t->page==1 && t->row<2 && x<397) return 0;
        if(t->page==2 && t->row==3 && lobby.found>0)
            down|=x<335?64:x>550?128:256;
        else down|=t->page==1 && x>=397 && x<510?64:256;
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
