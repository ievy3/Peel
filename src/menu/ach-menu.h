// SPDX-License-Identifier: GPL-3.0-or-later
// The Achievements tab of the pause tools: the set of the running game, five to a page, all of
// it or only what is still locked, and Y to forget every unlock of this game. Nothing else
// changes while the menu is open, because no frame runs.
#pragma once
enum { ACH_PAGE=4, ACH_ROWS=5, ACH_TOP=66, ACH_STEP=45, ACH_HEIGHT=40, ACH_MOST=1000 };

// The rows of the list are places in `index`, which holds the numbers of the set's achievements.
static struct {
    int locked_only,n,done;
    int ask;                                       // 1: asking whether to reset, 2: that failed
    unsigned points,total;
    uint16_t index[ACH_MOST];
    unsigned held;
    double repeat;
} ach_list;

static void ach_list_make(void) {
    struct peel_ach_item item;
    ach_list.n=ach_list.done=0;
    ach_list.points=ach_list.total=0;
    for(uint32_t i=0;i<ach_count();i++) {
        if(!ach_item(i,&item)) continue;
        ach_list.total+=item.points;
        if(item.unlocked) { ach_list.done++; ach_list.points+=item.points; }
        if((!item.unlocked || !ach_list.locked_only) && ach_list.n<ACH_MOST) ach_list.index[ach_list.n++]=(uint16_t)i;
    }
}

// Opens the tab where the player is: at the first locked one after the last unlock.
static void ach_menu_open(struct tool_view *t) {
    struct peel_ach_item item;
    int64_t latest=0;
    int after=-1,row=-1;
    ach_list_make();
    for(uint32_t i=0;i<ach_count();i++)
        if(ach_item(i,&item) && item.unlock_time && item.unlock_time>=latest) { latest=item.unlock_time; after=(int)i; }
    for(int pass=0;pass<2 && row<0;pass++,after=-1)
        for(int i=0;i<ach_list.n && row<0;i++)
            if(ach_list.index[i]>after && ach_item(ach_list.index[i],&item) && !item.unlocked) row=i;
    t->page=ACH_PAGE;
    t->row=row<0?0:row;
    ach_list.ask=0;
    ach_list.held=0;                               // a button still down from before starts anew
}

static void ach_menu_count(char *out,size_t size,int lang) {
    ach_list_make();
    if(ach_count()) snprintf(out,size,"%d / %u",ach_list.done,ach_count());
    else snprintf(out,size,"%s",TXT("No set","세트 없음","无成就集","無成就集"));
}

static void ach_menu_row(int y,int selected,const struct peel_ach_item *item,int lang) {
    pm_box(22,y,590,ACH_HEIGHT,10,selected?PM_ACCENT:PM_PANEL,255,0,0);
    uint32_t on=pm_light?0xffffff:0x1B1410;
    char value[48];
    if(item->unlocked) snprintf(value,sizeof value,"%s",TXT("Unlocked","달성","已达成","已達成"));
    else if(item->progress_target>1) snprintf(value,sizeof value,"%u / %u",item->progress_value,item->progress_target);
    else if(item->missable) snprintf(value,sizeof value,"%s",TXT("Missable","놓칠 수 있음","可能错过","可能錯過"));
    else snprintf(value,sizeof value,"%s",TXT("Locked","미달성","未达成","未達成"));
    tool_icon(34,y+ACH_HEIGHT/2,item->unlocked?MARK_CHECK:MARK_LOCK,selected?on:item->unlocked?PM_ACCENT:PM_DIM);
    char title[256];
    snprintf(title,sizeof title,"%.248s",item->title);
    // The title gets what the value leaves: a measured counter can be long.
    pm_fit(title,18,selected,590-44-18-16-pm_textw(16,1,value)/pm_X);
    pm_row_text(66,y+ACH_HEIGHT/2,0,18,selected,selected?on:item->unlocked?PM_INK:PM_DIM,title);
    pm_row_text(596,y+ACH_HEIGHT/2,2,16,1,selected?on:item->unlocked || item->missable?PM_ACCENT:PM_DIM,value);
}

// In place of the description: the question, or that it did not work.
static void ach_ask_draw(int lang) {
    int failed=ach_list.ask==2;
    pm_text(42,311,17,1,PM_ACCENT,failed?TXT("Could not reset","초기화하지 못했습니다","无法重置","無法重設"):
        TXT("Reset all achievements of this game?","이 게임의 업적을 모두 초기화할까요?","重置此游戏的全部成就？","重設此遊戲的全部成就？"));
    char text[HELP_BYTES];
    if(failed) snprintf(text,sizeof text,"%s",TXT("The files could not be written. Nothing was changed.",
        "파일을 쓸 수 없습니다. 바뀐 것은 없습니다.","无法写入文件。未作任何更改。","無法寫入檔案。未作任何變更。"));
    else snprintf(text,sizeof text,TXT(
        "All %d unlocked ones are locked again. Your game save is not touched. What this save has already done will not unlock again.",
        "달성한 %d개가 모두 미달성이 됩니다. 게임 세이브는 그대로입니다. 이 세이브에서 이미 한 일은 다시 달성되지 않습니다.",
        "已达成的 %d 项将全部变为未达成。游戏存档不受影响。此存档中已完成的事项不会再次达成。",
        "已達成的 %d 項將全部變為未達成。遊戲存檔不受影響。此存檔中已完成的事項不會再次達成。"),ach_list.done);
    pm_para(42,339,556,16,23,3,PM_INK,text);
}

static void ach_menu_draw(struct tool_view *t,int lang) {
    ach_list_make();
    pm_box(22,298,596,121,12,PM_PANEL,255,0,0);
    if(!ach_count()) {
        char text[HELP_BYTES];
        const char *root=ach_root();
        // Sets are only read when the game starts.
        if(ach.id && ach.result==PEEL_ACH_NO_SET) snprintf(text,sizeof text,TXT(
                "No achievement set for this game. Put %016llX.json in %.150s/sets, then start the game again.",
                "이 게임의 업적 세트가 없습니다. %016llX.json 파일을 %.150s/sets 에 넣고 게임을 다시 시작하세요.",
                "此游戏没有成就集。请将 %016llX.json 放入 %.150s/sets，然后重新启动游戏。",
                "此遊戲沒有成就集。請將 %016llX.json 放入 %.150s/sets，然後重新啟動遊戲。"),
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
        pm_para(42,314,556,17,26,3,PM_DIM,text);
        return;
    }
    char line[160];
    if(ach_list.ask) ach_ask_draw(lang);
    else {
        snprintf(line,sizeof line,TXT("Unlocked %d / %u   ·   %u / %u points","달성 %d / %u   ·   %u / %u점",
        "已达成 %d / %u   ·   %u / %u 分","已達成 %d / %u   ·   %u / %u 分"),ach_list.done,ach_count(),ach_list.points,ach_list.total);
        pm_text(42,311,15,1,PM_ACCENT,line);
    }
    int n=ach_list.n;
    if(!n) {
        if(ach_list.ask) return;
        pm_para(42,338,556,16,22,3,PM_INK,TXT("You have unlocked everything in this set.",
            "이 세트의 업적을 모두 달성했습니다.","已达成此成就集的全部成就。","已達成此成就集的全部成就。"));
        return;
    }
    if(t->row>=n) t->row=n-1;
    if(t->row<0) t->row=0;
    int top=t->row-t->row%ACH_ROWS;
    struct peel_ach_item item,chosen;
    memset(&chosen,0,sizeof chosen);
    for(int i=top;i<n && i<top+ACH_ROWS;i++) {
        if(!ach_item(ach_list.index[i],&item)) continue;
        ach_menu_row(ACH_TOP+ACH_STEP*(i-top),i==t->row,&item,lang);
        if(i==t->row) chosen=item;
    }
    // Where this page is in the list, beside the rows.
    int pages=(n+ACH_ROWS-1)/ACH_ROWS,track=ACH_STEP*ACH_ROWS-5;
    if(pages>1) {
        int size=track/pages<18?18:track/pages;
        pm_box(617,ACH_TOP,4,track,2,pm_light?0xe8e4df:0x34353e,255,0,0);
        pm_box(617,ACH_TOP+(track-size)*(top/ACH_ROWS)/(pages-1),4,size,2,PM_ACCENT,255,0,0);
    }
    if(ach_list.ask) return;
    // On the right: the selected one's points, the day it was unlocked, and where it is in the list.
    char when[48]="";
    time_t at=(time_t)chosen.unlock_time;
    struct tm day;
    if(chosen.unlocked && chosen.unlock_time>0 && localtime_r(&at,&day)) strftime(when,sizeof when,"%Y-%m-%d   ·   ",&day);
    if(chosen.unlocked && !chosen.unlock_time) snprintf(when,sizeof when,"%s   ·   ",TXT("From save","세이브에서 인정","来自存档","來自存檔"));
    char worth[40];
    ach_points(worth,sizeof worth,chosen.points,lang);
    snprintf(line,sizeof line,"%s   ·   %s%d / %d",worth,when,t->row+1,n);
    pm_rtext(598,311,15,0,PM_DIM,line);
    // Three lines hold nearly every description the format allows (255 bytes). A warning takes one.
    int warn=chosen.missable && !chosen.unlocked;
    pm_para(42,warn?333:336,556,16,22,warn?2:3,PM_INK,chosen.description);
    if(warn) pm_text(42,394,15,1,PM_ACCENT,TXT("The game stops offering this at some point.",
        "게임을 진행하면 더는 달성할 수 없게 됩니다.","推进游戏后将无法再达成。","推進遊戲後將無法再達成。"));
}

// Holding a direction goes on through a long list. Takes the buttons that are down now.
static unsigned ach_menu_repeat(unsigned buttons,double time) {
    unsigned way=buttons&0xF0;
    if(way!=ach_list.held) { ach_list.held=way; ach_list.repeat=time+.4; return 0; }
    if(!way || time<ach_list.repeat) return 0;
    ach_list.repeat=time+.09;
    return way;
}

// Up and down move by one and wrap; left and right move by a page and stop at the ends. X
// changes between everything and what is locked, and stays at the same one if it can.
static int ach_menu_event(struct tool_view *t,unsigned down,int x,int y) {
    ach_list_make();
    if(ach_list.ask) {
        // Only A resets, and only as an answer to the question. B goes back to the list.
        if(ach_list.ask==1 && (down&256) && !(down&1)) {
            ach_list.ask=ach_forget()?0:2;
            if(!ach_list.ask) { t->row=0; ach_list_make(); }
        } else if(down&(1|256)) ach_list.ask=0;
        return 0;
    }
    if((down&2) && ach_list.done) { ach_list.ask=1; return 0; }
    if((down&512) && ach_count()) {
        int at=t->row<ach_list.n?ach_list.index[t->row]:0;
        ach_list.locked_only=!ach_list.locked_only;
        ach_list_make();
        t->row=0;
        while(t->row<ach_list.n-1 && ach_list.index[t->row]<at) t->row++;
        return 0;
    }
    int n=ach_list.n;
    if(!n) { t->row=0; return 0; }
    if(t->row>=n) t->row=n-1;
    if(down&16) t->row=(t->row+n-1)%n;
    if(down&32) t->row=(t->row+1)%n;
    if(down&64) t->row=t->row>=ACH_ROWS?t->row-ACH_ROWS:0;
    if(down&128) t->row=t->row+ACH_ROWS<n?t->row+ACH_ROWS:n-1;
    if(x>=22 && x<618 && y>=ACH_TOP && y<ACH_TOP+ACH_STEP*ACH_ROWS && (y-ACH_TOP)%ACH_STEP<ACH_HEIGHT) {
        int i=t->row-t->row%ACH_ROWS+(y-ACH_TOP)/ACH_STEP;
        if(i<n) t->row=i;
    }
    return 0;
}
