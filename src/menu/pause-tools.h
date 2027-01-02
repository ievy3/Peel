// SPDX-License-Identifier: GPL-3.0-or-later
// A single pause row opens related controls. Keep the parent tabs intact.
#pragma once
#include "../include/peel_paths.h"
#include "room-control.h"
#define TXT(en,ko,cn,tw) pm_pick(lang,en,ko,cn,tw)
struct tool_view {
    int page,row,error,blocked;
    double next;
};
static const char *tool_title(int lang,int page) {
    if(page==4) return TXT("Achievements","업적","成就","成就");
    if(page==3) return TXT("Media","미디어","媒体","媒體");
    if(page==2) return TXT("Local wireless","근거리 통신","本地联机","本機連線");
    return TXT("Display","화면","显示","顯示");
}
static int tool_count(int page) { return page==2?(room_active() || lobby.state<0?1:6):page==1?5:4; }
// Display has five rows above the help box, so its rows sit closer together.
static int tool_step(int page) { return page==1?48:55; }
static int tool_height=48;
// The Achievements tab is only there when this build and this core can judge achievements.
static int tool_pages(void) { return ach_ready()?4:3; }
static int tool_tab(void) { return 600/tool_pages(); }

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
    uint32_t detail=selected?ink:PM_DIM;
    int mid=y+tool_height/2;
    if(selected) pm_box(20,y,600,tool_height,12,PM_ACCENT,255,0,0);
    if(selected) pm_box(9,mid-12,4,24,2,PM_ACCENT,255,0,0);
    tool_icon(36,mid,icon,selected?ink:PM_DIM);
    tool_text(69,mid,0,arrows==2?212:arrows?232:310,18,selected,ink,name);
    if(arrows) {
        int left=arrows==2?297:432;
        pm_arrow(left,mid,5,0,detail);
        pm_arrow(593,mid,5,1,detail);
        tool_text((left+593)/2,mid,1,593-left-28,17,selected,ink,value);
    } else {
        tool_text(594,mid,2,205,17,selected,ink,value);
    }
}
static void tool_help_at(int y,const char *caption,const char *help,int alert) {
    pm_box(20,y,600,422-y,12,PM_PANEL,255,0,0);
    tool_icon(38,y+22,alert?MARK_LOCK:MARK_INFO,PM_ACCENT);
    tool_text(70,y+22,0,520,17,1,PM_ACCENT,caption);
    pm_para(39,y+43,562,17,25,3,PM_INK,help);
}
static void tool_help(const char *caption,const char *help,int alert) { tool_help_at(296,caption,help,alert); }

static void tool_display(struct tool_view *t,int lang) {
    const char *labels[]={
        TXT("Top brightness","상단 밝기","上屏亮度","上螢幕亮度"),
        TXT("Bottom brightness","하단 밝기","下屏亮度","下螢幕亮度"),
        TXT("Top image position","상단 화면 위치","上屏画面位置","上螢幕畫面位置"),
        TXT("Border","여백 배경","边框背景","邊框背景"),
        TXT("Swap screens","화면 위아래 바꾸기","交换上下屏幕","交換上下螢幕")};
    int a=light_change(0,0),b=light_change(1,0);
    char values[2][24]={"-","-"};
    if(a>=0) snprintf(values[0],24,"%d%%",a);
    if(b>=0) snprintf(values[1],24,"%d%%",b);
    const char *position=top_edge==EDGE_TOP?TXT("Top","위쪽","顶部","頂部"):
        top_edge==EDGE_BOTTOM?TXT("Bottom","아래쪽","底部","底部"):TXT("Center","가운데","居中","置中");
    const char *const art[BORDER_N]={TXT("Black","검정","黑色","黑色"),"PNG",
        TXT("Gray","회색","灰色","灰色"),TXT("Navy","남색","深蓝","深藍"),
        TXT("Cream","크림색","米色","米色"),TXT("Orange","주황","橙色","橙色")};
    const char *rows[]={values[0],values[1],position,art[top_art],
        want_swap?TXT("On","켬","开","開"):TXT("Off","끔","关","關")};
    const int icons[]={MARK_TOP_LIGHT,MARK_BOTTOM_LIGHT,MARK_ALIGN_TOP,MARK_WALLPAPER,MARK_SWAP_SCREENS};
    tool_height=tool_step(1)-7;
    for(int i=0;i<5;i++) {
        int missing=i<2 && (i?b:a)<0;
        tool_row(68+tool_step(1)*i,t->row==i,icons[i],labels[i],
            missing?TXT("Unavailable","사용 불가","不可用","無法使用"):rows[i],!missing,missing);
        int mid=68+tool_step(1)*i+tool_height/2;
        uint32_t fg=t->row==i?(pm_light?0xffffff:0x1b1410):PM_DIM;
        if(i<2 && !missing) {
            int level=i?b:a;
            pm_box(311,mid-3,84,6,3,pm_light?0xe8e4df:0x4a4b54,255,0,0);
            if(level>0) {
                int amount=(84*level+99)/100;
                pm_box(311,mid-3,amount,6,amount<6?amount/2:3,fg,255,0,0);
            }
        } else if(i==3 && top_art!=BORDER_PNG) {
            pm_box(373,mid-10,22,20,5,fg,255,0,0);
            pm_box(375,mid-8,18,16,3,border_rgb[top_art],255,0,0);
        }
    }
    tool_height=48;
    const char *help=t->row<2?
        TXT("Adjust this panel for this session. Exit the game to restore its previous brightness.",
            "이 화면의 밝기만 바꿉니다. 게임을 종료하면 원래 밝기로 돌아갑니다.",
            "只调整此屏幕的亮度。退出游戏后恢复原亮度。","只調整此螢幕的亮度。退出遊戲後恢復原亮度。"):
        t->row==2?TXT("Place the top image at the top, center or bottom. Only visible when there are bars.",
            "상단 화면을 위, 가운데, 아래 중 한 곳에 맞춥니다. 여백이 있을 때만 차이가 보입니다.",
            "将上屏画面放在顶部、居中或底部。仅在有留白时可见。","將上螢幕畫面放在頂部、置中或底部。僅在有留白時可見。"):
        t->row==3?TXT("Color of the bars around the top image. A color hides backlight glow. Add " PEEL_DATA_ROOT "/background.png to pick PNG.",
            "상단 화면 여백의 색입니다. 검정이 아니면 빛샘이 덜 보입니다. PNG는 " PEEL_DATA_ROOT "/background.png 를 씁니다.",
            "上屏留白的颜色，可减轻漏光。放入 " PEEL_DATA_ROOT "/background.png 后可选择 PNG。",
            "上螢幕留白的顏色，可減輕漏光。放入 " PEEL_DATA_ROOT "/background.png 後可選擇 PNG。"):
        top_touch.fd>=0?TXT("Show the game's touch screen on the upper panel and touch it there. Menus stay in place.",
            "게임의 터치 화면을 위 패널에 보여 주고 위에서 직접 터치합니다. 메뉴 위치는 그대로입니다.",
            "将游戏的触摸屏显示在上方并直接触摸。菜单位置不变。","將遊戲的觸控螢幕顯示在上方並直接觸控。選單位置不變。"):
        TXT("Show the game's touch screen on the upper panel. Touch the same spot on the lower panel. Menus stay in place.",
            "게임의 터치 화면을 위 패널에 보여 줍니다. 터치는 아래 패널의 같은 자리를 누르세요. 메뉴 위치는 그대로입니다.",
            "将游戏的触摸屏显示在上方。请触摸下屏的相同位置。菜单位置不变。","將遊戲的觸控螢幕顯示在上方。請觸控下螢幕的相同位置。選單位置不變。");
    if(t->error==1) help=TXT("Cannot change brightness.","밝기를 변경할 수 없습니다.","无法更改亮度。","無法變更亮度。");
    if(t->error==2) help=TXT("Cannot save settings.","설정을 저장할 수 없습니다.","无法保存设置。","無法儲存設定。");
    if(t->error==3) help=TXT("Check " PEEL_DATA_ROOT "/background.png (up to 2 MP, 8 MiB).",
        PEEL_DATA_ROOT "/background.png 를 확인하세요. 최대 2백만 화소, 8 MiB입니다.",
        "请检查 " PEEL_DATA_ROOT "/background.png（最多 200 万像素，8 MiB）。","請檢查 " PEEL_DATA_ROOT "/background.png（最多 200 萬像素，8 MiB）。");
    const char *caption=t->error?TXT("Check setting","설정 확인","检查设置","檢查設定"):
        t->row<2?TXT("This session","이번 실행에만 적용","仅本次游戏","限本次遊戲"):
        TXT("All games, when you resume","전체 게임 · 게임으로 돌아가면 적용","所有游戏 · 返回游戏后生效","所有遊戲 · 返回遊戲後生效");
    tool_help_at(309,caption,help,t->error);
}

#include "room-menu.h"
#include "media-menu.h"
#include "ach-menu.h"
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
    if(t->page==ACH_PAGE && ach_list.ask) {
        // A question: no, or yes. After a failure there is only the way back. Yes is not where the
        // hint was that asked, so that a second tap there does not answer.
        const char *no=ach_list.ask==2?TXT("Back","뒤로","返回","返回"):TXT("Cancel","취소","取消","取消");
        if(touch<0) {
            pm_chip(x[0],PM_FOOT_Y,"B",no,0);
            if(ach_list.ask==1) pm_chip(300,PM_FOOT_Y,"A",TXT("Reset","초기화","重置","重設"),1);
        } else if(touch<165) return 1;
        else if(touch>=250 && touch<440 && ach_list.ask==1) return 256;
        return 0;
    }
    if(t->page==ACH_PAGE && ach_count()) {
        labels[1]=TXT("Reset","초기화","重置","重設");
        x[1]=470;
        labels[2]=ach_list.locked_only?TXT("Show all","전체 보기","显示全部","顯示全部"):
            TXT("Locked only","미달성만","仅未达成","僅未達成");
        x[2]=144; x[3]=330;
    }
    for(int i=0;i<5;i++) {
        int filter=t->page==ACH_PAGE && ach_count() && (i==2 || (i==1 && ach_list.done));
        if((!search && (i==1 || i==2) && !filter) || (typing && i==3))continue;
        if(i==4 && (t->blocked || t->page==ACH_PAGE))continue;
        if(touch<0)pm_chip(x[i],PM_FOOT_Y,keys[i],labels[i],i==4);
        else {
            const int start[]={0,120,265,375,495},end[]={120,265,375,495,640};
            int left=search?start[i]:i==3?235:start[i];
            int right=search?end[i]:i==0?165:i==3?410:end[i];
            if(t->page==ACH_PAGE && ach_count()) {
                left=i==0?0:i==2?135:i==3?322:460; right=i==0?135:i==2?322:i==3?460:640;
            }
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
        int width=tool_tab(),x=20+width*(i-1);
        if(i==t->page) {
            pm_box(x+2,15,width-4,38,10,pm_light?0xffdfbd:0x523522,255,0,0);
            pm_box(x+width/2-24,60,48,3,1,PM_ACCENT,255,0,0);
        }
        tool_text(x+width/2,34,1,width-12,17,1,i==t->page?PM_ACCENT:PM_DIM,tool_title(lang,i));
    }
    t->blocked=t->page==2 && !lobby.field && (scanning || !rooms_supported());
    // Group brightness separately from persistent display options. Pair related
    // actions on the wireless and media tabs. The keyboard owns its full panel.
    if(t->page!=ACH_PAGE && (t->page!=2 || !lobby.field)) {
        int count=tool_count(t->page),step=tool_step(t->page);
        for(int i=0;i<count;) {
            int rows=count-i<2?1:t->page==1 && i==2?3:2;
            int y=68+i*step;
            pm_box(20,y,600,rows*step-7,13,PM_PANEL,255,0,0);
            for(int j=1;j<rows;j++)card_divider(y+j*step-4);
            i+=rows;
        }
    }
    if(t->page==1) tool_display(t,lang);
    if(t->page==2) room_draw(t,lang);
    if(t->page==3) media_draw(t,lang);
    if(t->page==ACH_PAGE) ach_menu_draw(t,lang);
    tool_footer(t,lang,-1);
    pm_oy=0;
}

// Step over PNG when the picture is missing. A broken one also reports why.
static int border_next(struct tool_view *t,int dir) {
    int next=(top_art+dir+BORDER_N)%BORDER_N;
    if(next!=BORDER_PNG) return next;
    unsigned char *data=art_decode();
    if(data) { free(data); return next; }
    if(!access(PANEL_PNG,F_OK)) t->error=3;
    return (next+dir+BORDER_N)%BORDER_N;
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
    if(t->page==ACH_PAGE && ach_list.ask) return ach_menu_event(t,down,x,y);
    if(down&1) { t->page=0; return 0; }
    if((down&3072) || (y>=10 && y<58 && x>=20 && x<620)) {
        t->page=(down&3072)?1+(t->page-1+((down&2048)?1:n-1))%n:1+(x-20)/tool_tab();
        t->row=0; t->next=0;
        if(t->page==2) room_refresh();
        if(t->page==ACH_PAGE) ach_menu_open(t);
        return 0;
    }
    if(t->page==ACH_PAGE) return ach_menu_event(t,down,x,y);
    if(down&48) { t->row=(t->row+((down&32)?1:count-1))%count; return 0; }
    if(x>=20 && x<620 && y>=68 && y<68+tool_step(t->page)*count && (y-68)%tool_step(t->page)<tool_step(t->page)-7) {
        t->row=(y-68)/tool_step(t->page);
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
    } else {
        int art=t->row==3?border_next(t,dir):top_art;
        if(!layout_save(t->row==2?(top_edge+dir+EDGE_N)%EDGE_N:top_edge,art,
                        t->row==4?!want_swap:want_swap)) t->error=2;
    }
    return 0;
}
#undef TXT
