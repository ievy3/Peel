// SPDX-License-Identifier: GPL-3.0-or-later
// The Achievements tab of the pause tools: the set of the running game, four to a page, with
// what is unlocked. Read only. Nothing changes while the menu is open, because no frame runs.
#pragma once
enum { ACH_PAGE=4, ACH_ROWS=4 };

static void ach_menu_row(int y,int selected,const struct peel_ach_item *item,int lang) {
    pm_box(22,y,596,49,11,selected?PM_PANEL:PM_HERO,255,0,0);
    if(selected) pm_box(24,y+10,5,29,2,PM_ACCENT,255,0,0);
    char value[40];
    if(item->unlocked) snprintf(value,sizeof value,"%s",TXT("Unlocked","달성","已达成","已達成"));
    else if(item->progress_target) snprintf(value,sizeof value,"%u / %u",item->progress_value,item->progress_target);
    else snprintf(value,sizeof value,"-");
    char title[256];
    snprintf(title,sizeof title,"%s",item->title);
    // The title gets what the value leaves: a measured counter can be long.
    pm_fit(title,18,selected,596-44-20-pm_textw(18,1,value)/pm_X);
    pm_row_text(44,y+24,0,18,selected,item->unlocked?PM_INK:PM_DIM,title);
    pm_row_text(596,y+24,2,18,1,item->unlocked?PM_ACCENT:PM_DIM,value);
}

static void ach_menu_draw(struct tool_view *t,int lang) {
    int n=(int)ach_count();
    pm_box(22,305,596,114,12,PM_PANEL,255,0,0);
    if(!n) {
        char text[HELP_BYTES];
        const char *root=envs("PEEL_ACH_DIR","/data/peel/achievements");
        // Sets are only read at game start and only fetched from the library, never from here.
        if(ach.id && ach.result==PEEL_ACH_NO_SET) snprintf(text,sizeof text,TXT(
                "No achievement set for this game. Quit, then choose Tools → Achievement set for it in the library, or put %016llX.json in %.150s/sets.",
                "이 게임의 업적 세트가 없습니다. 게임을 끝낸 뒤 게임 목록의 관리 → 업적 세트에서 받거나, %016llX.json 파일을 %.150s/sets 에 두세요.",
                "此游戏没有成就集。请退出游戏，在游戏库的 管理 → 成就集 中获取，或将 %016llX.json 放入 %.150s/sets。",
                "此遊戲沒有成就集。請退出遊戲，在遊戲庫的 管理 → 成就集 中取得，或將 %016llX.json 放入 %.150s/sets。"),
            (unsigned long long)ach.id,root);
        else if(ach.id) snprintf(text,sizeof text,TXT(
                "The set file %016llX.json can not be used: %.160s",
                "세트 파일 %016llX.json 을 사용할 수 없습니다: %.160s",
                "无法使用成就集文件 %016llX.json：%.160s",
                "無法使用成就集檔案 %016llX.json：%.160s"),
            (unsigned long long)ach.id,ach.error);
        else if(ach.waited>600) snprintf(text,sizeof text,"%s",TXT("This title has no ID, so it can not have an achievement set.",
            "이 타이틀에는 ID가 없어서 업적 세트를 쓸 수 없습니다.","此程序没有 ID，无法使用成就集。","此程式沒有 ID，無法使用成就集。"));
        else snprintf(text,sizeof text,"%s",TXT("The game is still starting.","게임을 시작하는 중입니다.","游戏仍在启动。","遊戲仍在啟動。"));
        pm_para(42,320,556,17,26,3,PM_DIM,text);
        return;
    }
    if(t->row>=n) t->row=n-1;
    if(t->row<0) t->row=0;
    int top=t->row-t->row%ACH_ROWS,done=0;
    unsigned points=0,total=0;
    struct peel_ach_item item,chosen;
    memset(&chosen,0,sizeof chosen);
    for(int i=0;i<n;i++) {
        if(!ach_item((uint32_t)i,&item)) continue;
        total+=item.points;
        if(item.unlocked) { done++; points+=item.points; }
        if(i>=top && i<top+ACH_ROWS) ach_menu_row(68+55*(i-top),i==t->row,&item,lang);
        if(i==t->row) chosen=item;
    }
    char line[160];
    snprintf(line,sizeof line,TXT("Unlocked %d / %d   ·   %u / %u points","달성 %d / %d   ·   %u / %u 점",
        "已达成 %d / %d   ·   %u / %u 分","已達成 %d / %d   ·   %u / %u 分"),done,n,points,total);
    pm_text(42,318,15,1,PM_ACCENT,line);
    // On the right: the selected one's points, the day it was unlocked, and where it is in the list.
    char when[32]="";
    time_t at=(time_t)chosen.unlock_time;
    struct tm day;
    if(chosen.unlocked && chosen.unlock_time>0 && localtime_r(&at,&day)) strftime(when,sizeof when,"%Y-%m-%d   ·   ",&day);
    char worth[40];
    snprintf(worth,sizeof worth,TXT("%u points","%u점","%u 分","%u 分"),chosen.points);
    snprintf(line,sizeof line,"%s   ·   %s%d / %d",worth,when,t->row+1,n);
    pm_rtext(598,318,15,0,PM_DIM,line);
    // Three lines hold nearly every description the format allows (255 bytes).
    pm_para(42,343,556,16,22,3,chosen.unlocked?PM_INK:PM_DIM,chosen.description);
}

// Up and down move by one and wrap; left and right move by a page and stop at the ends.
static int ach_menu_event(struct tool_view *t,unsigned down,int x,int y) {
    int n=(int)ach_count();
    if(!n) { t->row=0; return 0; }
    if(t->row>=n) t->row=n-1;
    if(down&16) t->row=(t->row+n-1)%n;
    if(down&32) t->row=(t->row+1)%n;
    if(down&64) t->row=t->row>=ACH_ROWS?t->row-ACH_ROWS:0;
    if(down&128) t->row=t->row+ACH_ROWS<n?t->row+ACH_ROWS:n-1;
    if(x>=22 && x<618 && y>=68 && y<68+55*ACH_ROWS && (y-68)%55<49) {
        int i=t->row-t->row%ACH_ROWS+(y-68)/55;
        if(i<n) t->row=i;
    }
    return 0;
}
