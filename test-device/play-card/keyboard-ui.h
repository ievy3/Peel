// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static void keyboard_icon(int x,int y,int size,int mark,uint32_t ink) {
    peel_mark(pm_px+(size_t)pm_u(y)*pm_pitch+pm_u(x),pm_pitch,pm_u(size),mark,ink);
}
static void keyboard_languages(const struct keyboard_view* v,int lang) {
    pm_box(0,0,640,480,0,0x08090D,174,0,0);
    pm_box(132,30,376,428,20,0x08090D,90,0,0);
    pm_box(132,26,376,428,20,PM_PANEL,255,PM_DIM,82);
    keyboard_icon(166,45,26,MARK_REGION,PM_ACCENT);
    pm_row_text(204,58,0,21,1,PM_INK,pm_pick(lang,"Keyboard language","키보드 언어","键盘语言","鍵盤語言"));
    for(int i=0;i<KB_LANG_COUNT;i++) {
        const struct keyboard_key* k=&v->languages[i];
        int focused=i==v->cursor,active=i==v->current;
        uint32_t ink=focused?(pm_light?0xFFFFFF:0x211604):active?PM_ACCENT:PM_INK;
        if(focused)pm_box(k->x,k->y,k->w,k->h,11,PM_ACCENT,255,0,0);
        pm_row_text(k->x+22,k->y+k->h/2.,0,21,1,ink,k->label);
        if(active)keyboard_icon(k->x+k->w-44,k->y+12,24,MARK_CHECK,ink);
    }
    pm_box(155,405,330,1,0,PM_DIM,64,0,0);
    card_center(320,417,16,1,PM_DIM,pm_pick(lang,"A Choose     B Back","A 선택     B 뒤로","A 选择     B 返回","A 選擇     B 返回"));
}
// Draw a single panel. Coordinates are shared with the touch hit boxes.
static void keyboard_paint(uint32_t* pixels,int width,int height,int lang) {
    const struct keyboard_view* v=keyboard_display(lang);
    pm_px=pixels;pm_pitch=pm_W=width;pm_H=height;pm_oy=0;pm_X=height/480.;
    for(int i=0;i<width*height;i++)pixels[i]=PM_HERO;
    char line[1100],counter[40];
    const char* title=v->numeric?pm_pick(lang,"Enter a number","숫자 입력","输入数字","輸入數字"):
                                 pm_pick(lang,"Text input","문자 입력","文字输入","文字輸入");
    if(v->error_only) {
        pm_para(28,62,584,21,29,10,PM_INK,v->error);
    } else {
        snprintf(line,sizeof line,"%s",*v->error?v->error:*v->hint?v->hint:title);
        pm_fit(line,18,1,*v->page?304:468);
        pm_row_text(21,18,0,18,1,*v->error?(pm_light?0xAE2510:0xFF9978):PM_INK,line);
        snprintf(counter,sizeof counter,"%d / %d",v->used,v->limit);
        pm_row_text(619,18,2,16,1,v->used==v->limit?PM_ACCENT:PM_DIM,counter);
        pm_box(20,37,600,53,11,PM_PANEL,255,PM_DIM,88);
        const char* tail=v->tail;
        double available=552;
        if(*v->reading) {
            pm_row_text(602,63,2,23,1,PM_ACCENT,v->reading);
            available-=pm_textw(23,1,v->reading)/pm_X+12;
            if(*v->page)pm_row_text(474,18,2,16,1,PM_ACCENT,v->page);
        }
        while(*tail && pm_textw(26,1,tail)>pm_u(available))pm_utf8(&tail);
        pm_row_text(35,63,0,26,1,PM_INK,tail);
        pm_box(38+pm_textw(26,1,tail)/pm_X,49,2,28,1,PM_ACCENT,255,0,0);
    }
    for(int i=0;i<v->count;i++) {
        const struct keyboard_key* k=&v->keys[i];
        int selected=i==v->focus;
        int accept=k->action==KB_BUTTON && (k->value==v->buttons-1 || v->error_only);
        int active=k->action==KB_SHIFT && v->shift;
        int locked=active && v->shift==KB_LOCKED;
        int letter=k->action==KB_LETTER || k->action==KB_CANDIDATE;
        double sz=letter?(v->numeric?26:23):k->action==KB_BUTTON?20:k->action==KB_LANGUAGE?19:17;
        if(sz==17 && (lang==2 || lang==3) && k->w>=76)sz=18;
        uint32_t face=letter?(pm_light?0xFFFFFF:0x33363E):PM_PANEL;
        uint32_t ink=selected?(pm_light?0xFFFFFF:0x231801):active || accept?PM_ACCENT:PM_INK;
        pm_box(k->x,k->y,k->w,k->h,10,selected?PM_ACCENT:face,255,
               accept || selected?PM_ACCENT:PM_DIM,accept || selected?255:58);
        snprintf(line,sizeof line,"%s",k->label);
        int language=k->action==KB_LANGUAGE;
        if(language)keyboard_icon(k->x+14,k->y+12,24,MARK_REGION,selected?ink:PM_ACCENT);
        if(locked)keyboard_icon(k->x+6,k->y+15,19,MARK_LOCK,ink);
        pm_fit(line,sz,1,k->w-(language?52:locked?32:10));
        pm_row_text(k->x+k->w/2.+(language?16:locked?10:0),k->y+k->h/2.,1,sz,1,ink,line);
        if(active && !locked)pm_box(k->x+(k->w-20)/2,k->y+k->h-7,20,2,1,ink,255,0,0);
    }
    if(v->picker){keyboard_languages(v,lang);return;}
    if(v->error_only)return;
    const char* edit=pm_pick(lang,"A Type    B Delete","A 입력    B 지움","A 输入    B 删除","A 輸入    B 刪除");
    const char* shift=pm_pick(lang,"    X Shift    Y Language","    X 시프트    Y 언어","    X 切换    Y 语言","    X 切換    Y 語言");
    if(v->shift==KB_LOCKED)shift=pm_pick(lang,"    X Unlock    Y Language","    X 고정 해제    Y 언어","    X 解锁    Y 语言","    X 解鎖    Y 語言");
    else if(v->mode==KB_SYMBOLS)shift=pm_pick(lang,"    Y Language","    Y 언어","    Y 语言","    Y 語言");
    else if(v->mode==KB_HANS || v->mode==KB_HANT) {
        shift=*v->reading?pm_pick(lang,"    X Pick    L/R Page","    X 선택    L/R 넘김","    X 选字    L/R 翻页","    X 選字    L/R 翻頁"):
                          pm_pick(lang,"    X 简/繁    Y Language","    X 简/繁    Y 언어","    X 简/繁    Y 语言","    X 简/繁    Y 語言");
    } else if(v->mode==KB_KANA)shift=pm_pick(lang,"    X かな/カナ    Y Language","    X かな/カナ    Y 언어","    X かな/カナ    Y 语言","    X かな/カナ    Y 語言");
    const char* send=pm_pick(lang,"    START OK","    START 확인","    START 确认","    START 確認");
    const char* back=pm_pick(lang,"    SELECT Cancel","    SELECT 취소","    SELECT 取消","    SELECT 取消");
    snprintf(line,sizeof line,"%s%s%s%s",edit,v->numeric?"":shift,send,v->buttons>1?back:"");
    double sz=16;
    while(sz>12 && pm_textw(sz,1,line)>pm_u(604))sz--;
    card_center(320,450,sz,1,PM_DIM,line);
}

static int keyboard_plane(void) {
    drmModeAtomicReq* r=drmModeAtomicAlloc();
    if(!r)return -1;
    int fb=drmModeAtomicAddProperty(r,scr[1^screens_swapped].plane,scr[1^screens_swapped].p_fb,m_fb);
    native_panel_at(r,1^screens_swapped,0);
    int err=fb<0?fb:drmModeAtomicCommit(drm_fd,r,0,NULL);
    drmModeAtomicFree(r);
    return err;
}

// The selector runs synchronously during retro_run, sharing keyboard display and input ownership.
static struct {
    const char* const* names;
    int count,focus,cancel,done,result;
} chooser;
static void mii_paint(uint32_t* pixels,int lang) {
    pm_px=pixels;pm_pitch=pm_W=PW;pm_H=PH;pm_oy=0;pm_X=PH/480.;
    for(int i=0;i<PW*PH;i++)pixels[i]=PM_HERO;
    pm_row_text(28,31,0,23,1,PM_INK,pm_pick(lang,"Choose a Mii","Mii 선택","选择 Mii","選擇 Mii"));
    int start=chooser.focus/6*6;
    char page[24];snprintf(page,sizeof page,"%d / %d",start/6+1,(chooser.count+5)/6);
    pm_row_text(609,31,2,18,1,PM_DIM,page);
    for(int i=start;i<start+6 && i<chooser.count;i++) {
        int y=62+56*(i-start),focus=i==chooser.focus;
        pm_box(24,y,592,50,12,focus?PM_ACCENT:PM_PANEL,255,0,0);
        char line[96];snprintf(line,sizeof line,"%02d   %s",i,chooser.names[i]);
        pm_row_text(48,y+25,0,22,1,focus?(pm_light?0xffffff:0x211604):PM_INK,line);
    }
    pm_row_text(35,437,0,19,1,PM_INK,"<");
    pm_row_text(320,437,1,18,1,PM_INK,chooser.cancel?
        pm_pick(lang,"A  OK     B  Cancel","A  확인     B  취소","A  确定     B  取消","A  確定     B  取消"):
        pm_pick(lang,"A  OK","A  확인","A  确定","A  確定"));
    pm_row_text(605,437,2,19,1,PM_INK,">");
}
static int mii_input(int down,int x,int y) {
    if(x>=24 && x<616 && y>=62 && y<398 && (y-62)%56<50){
        int i=chooser.focus/6*6+(y-62)/56;
        if(i<chooser.count){chooser.focus=i;down=256;}
    }
    if(x>=0 && y>=406)down=x<130?64:x>=510?128:x>=320 && chooser.cancel?1:256;
    if(down&256){chooser.done=1;chooser.result=chooser.focus;}
    else if((down&(1|4)) && chooser.cancel){chooser.done=1;chooser.result=-1;}
    else if(down&16)chooser.focus=(chooser.focus+chooser.count-1)%chooser.count;
    else if(down&32)chooser.focus=(chooser.focus+1)%chooser.count;
    else if(down&(64|1024))chooser.focus=chooser.focus>=6?chooser.focus-6:0;
    else if(down&(128|2048))chooser.focus=chooser.focus+6<chooser.count?chooser.focus+6:chooser.count-1;
    return 1;
}
static void keyboard_run(void) {
    const char* ml=envs("PEEL_MENU_LANGUAGE","en");
    int lang=!strcmp(ml,"ko")?1:!strcmp(ml,"zh-cn")?2:!strcmp(ml,"zh-hant")?3:0;
    pm_light=!strcmp(envs("PEEL_THEME","dark"),"light");
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME,&ts);ts.tv_sec++;
    pthread_mutex_lock(&mx);
    while(b_ready>=0 || pending>0)if(pthread_cond_timedwait(&cv,&mx,&ts))break;
    int src=b_front,busy=pending>0 || b_ready>=0;
    meter_break(&meter);
    pthread_mutex_unlock(&mx);
    uint32_t* pixels=NULL;
    int visible=0;
    if(busy || src<0 || PW<=0 || PH<=0 || pm_fonts_open(envs("PEEL_MENU_FONTS","/usr/share/banana")))goto cleanup;
    pixels=malloc((size_t)PW*PH*sizeof(*pixels));
    if(!pixels || m_make_wh(PW,PH))goto cleanup;
    struct pollfd pf[5];int np=0;
    for(int i=0;i<n_pad;i++)pf[np++]=(struct pollfd){pad_fd[i],POLLIN,0};
    if(touch_fd>=0)pf[np++]=(struct pollfd){touch_fd,POLLIN,0};
    int redraw=1,ptouch=0;
    uint16_t prev=0;
    while(!quit_req && (chooser.names?!chooser.done:keyboard_pending())) {
        if(redraw) {
            if(chooser.names)mii_paint(pixels,lang);
            else keyboard_paint(pixels,PW,PH,lang);
            for(int y=0;y<PH;y++)memcpy(m_px+y*m_pitch,pixels+y*PW,PW*sizeof(*pixels));
            if(!visible) {
                if(keyboard_plane())break;
                visible=1;
                input_poll();prev=pad_raw();ptouch=t_down;
                pad_hit=t_tap=menu_req=0;
            }
            redraw=0;
        }
        poll(pf,np,100);
        input_poll();
        if(stdin_on)stdin_poll();
        uint16_t held=pad_raw(),down=(held&~prev)|pad_hit;
        prev=held;pad_hit=0;
        int tapped=t_tap || (t_down && !ptouch);
        ptouch=t_down;t_tap=0;
        if(quit_req)break;
        if(menu_req){menu_req=0;redraw=chooser.names?mii_input(4,-1,-1):keyboard_cancel();continue;}
        int x=-1,y=-1;
        if(tapped && t_maxx>t_minx && t_maxy>t_miny) {
            x=(t_x-t_minx)*640./(t_maxx-t_minx);
            y=(t_y-t_miny)*480./(t_maxy-t_miny);
        }
        if(!f_held && (down || tapped))redraw=chooser.names?mii_input(down,x,y):keyboard_input(down,x,y);
    }
cleanup:
    // A mandatory prompt has no valid cancel result. Keep its composition
    // intact so the outer loop can present a frame and retry the overlay.
    int retry=!chooser.names && !visible && !quit_req && !keyboard_cancel();
    if(visible && !quit_req)commit_game(src);
    pthread_mutex_lock(&mx);scr[0].have_seq=scr[1].have_seq=0;pthread_mutex_unlock(&mx);
    pm_fonts_close();m_free();free(pixels);
    resume_mask=pad_raw();touch_hold();
    menu_req=state_shortcut=pad_hit=t_tap=0;
    // A prompt that never appears would hold the game forever. Give up after about ten seconds
    // and stop like earlier releases did. The core still writes the game's own saves on exit.
    static int warned;
    if(retry && warned>=40) {
        // No quick save: the game is waiting for the keyboard result.
        say("SWKBD: lower screen unavailable, stopping without quick save");
        quit_req=1;
    } else if(retry) {
        if(warned%16==0) {
            if(!warned)say("SWKBD: lower screen unavailable, retrying");
            // Draw the notice again before it times out.
            notice_render(0,0,0,1,pm_pick(lang,"Keyboard unavailable, retrying","키보드 표시 재시도 중",
                                            "正在重试显示键盘","正在重試顯示鍵盤"));
        }
        warned++;
        usleep(250000);
    } else warned=0;
}

static int mii_prompt_run(const char* const* names,int count,int cancel,unsigned initial) {
    say("Mii selector opened");
    chooser.names=names;chooser.count=count;chooser.cancel=cancel;
    chooser.focus=initial<(unsigned)count?(int)initial:0;
    chooser.done=chooser.result=0;
    keyboard_run();
    chooser.names=NULL;
    say("Mii selector %s",!chooser.done?"unavailable":chooser.result<0?"cancelled":"confirmed");
    return chooser.result;
}
int peel_pick_mii_v1(void* record,unsigned size,int cancel,unsigned initial) {
    return mii_choose(record,size,cancel,initial,mii_prompt_run);
}
