// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static const char *room_message(int lang) {
    if(lobby.state<0) return TXT("Requires a wireless-enabled core","통신 지원 코어 필요","需要支持联机的核心","需要支援連線的核心");
    if(scanning) return TXT("Searching Wi-Fi…","Wi-Fi 검색 중…","正在搜索…","正在搜尋…");
    if(lobby.problem==1) return TXT("Enter IPv4 or IPv4:port","IPv4 또는 IPv4:포트 입력","输入 IPv4 或 IPv4:端口","輸入 IPv4 或 IPv4:連接埠");
    if(lobby.problem==2) return TXT("Check Wi-Fi and try again","Wi-Fi 확인 후 재시도","检查 Wi-Fi 后重试","檢查 Wi-Fi 後重試");
    if(lobby.problem==3) return TXT("No Peel rooms found","Peel 방을 찾지 못함","未找到 Peel 房间","找不到 Peel 房間");
    if(lobby.state==1) return TXT("Connecting…","연결 중…","正在连接…","正在連線…");
    if(lobby.state==2) return TXT("Connected","연결됨","已连接","已連線");
    if(lobby.state==3) {
        const char *e=lobby.info.error;
        if(!strcmp(e,"wrong_password")) return TXT("Wrong password","비밀번호 불일치","密码错误","密碼錯誤");
        if(!strcmp(e,"room_full")) return TXT("Room full","방이 가득 참","房间已满","房間已滿");
        if(!strcmp(e,"wrong_version")) return TXT("Version mismatch","버전 불일치","版本不符","版本不符");
        if(!strcmp(e,"lost_connection")) return TXT("Connection lost","연결 끊김","连接中断","連線中斷");
        if(!strcmp(e,"banned") || !strcmp(e,"kicked")) return TXT("Removed by host","방장이 내보냄","被房主移出","被房主移出");
        if(strstr(e,"_taken")) return TXT("Name or device in use","이름 또는 기기 중복","名称或设备重复","名稱或裝置重複");
        return TXT("Check address and Wi-Fi","주소 및 Wi-Fi 확인","检查地址及 Wi-Fi","檢查位址及 Wi-Fi");
    }
    return TXT("Offline","연결 안 됨","未连接","未連線");
}
static const char *room_label(int field,int lang) {
    if(field==1) return TXT("Nickname","이름","昵称","暱稱");
    if(field==2) return TXT("Password","비밀번호","密码","密碼");
    return TXT("Address","주소","地址","位址");
}
static const char *room_keys(void) {
    if(lobby.field==3) return "1234567890.:";
    return lobby.shift?"1234567890QWERTYUIOPASDFGHJKL_ZXCVBNM.- ":"1234567890qwertyuiopasdfghjkl_zxcvbnm.- ";
}
static void room_keyboard(int lang) {
    int cols=lobby.field==3?6:10;
    const char *keys=room_keys();
    pm_row_text(32,86,0,18,1,PM_DIM,room_label(lobby.field,lang));
    if(lobby.problem) pm_row_text(600,86,2,16,1,PM_ACCENT,lobby.problem==4?
        TXT("4 to 20 characters","4~20자","4 至 20 个字符","4 至 20 個字元"):room_message(lang));
    pm_row_text(600,122,2,18,1,PM_INK,lobby.field==2 && *lobby.edit?"********":lobby.edit);
    for(int i=0;keys[i];i++) {
        int x=24+i%cols*(592/cols),y=155+i/cols*52;
        pm_box(x,y,592/cols-4,47,9,PM_PANEL,255,i==lobby.key?PM_ACCENT:PM_PANEL,255);
        char c[2]={keys[i],0};
        pm_row_text(x+296/cols-2,y+23,1,21,1,i==lobby.key?PM_ACCENT:PM_INK,*c==' '?"_ _":c);
    }
    pm_row_text(110,396,1,18,1,PM_DIM,"X  DEL");
    if(cols==10) pm_row_text(310,396,1,18,1,PM_DIM,"Y  Aa");
    pm_row_text(520,396,1,18,1,PM_ACCENT,"START  OK");
}
static void room_draw(struct tool_view *t,int lang) {
    if(lobby.field) { room_keyboard(lang);return; }
    if(lobby.state>=0 && !room_active()) {
        char found[60]="";
        if(lobby.found>0) {
            struct room_peer *peer=&lobby.peers[lobby.pick];
            snprintf(found,sizeof found,"< %d/%d  %s  (%d)%s >",lobby.pick+1,lobby.found,
                     peer->address,peer->players,peer->locked?" *":"");
        }
        const char *labels[]={room_label(1,lang),room_label(2,lang),
            TXT("Host room","방 만들기","创建房间","建立房間"),
            TXT("Find Peel rooms","Peel 방 찾기","搜索 Peel 房间","搜尋 Peel 房間"),
            room_label(3,lang),TXT("Join room","방 참가","加入房间","加入房間")};
        const char *values[]={*lobby.name?lobby.name:TXT("Auto","자동","自动","自動"),
            *lobby.password?"********":TXT("Optional","선택 사항","可选","選填"),
            "24872",found,*lobby.address?lobby.address:"IPv4",">"};
        for(int i=0;i<6;i++) tool_row(68+55*i,t->row==i,labels[i],values[i]);
    } else if(room_active()) {
        tool_row(68,1,TXT("Leave room","방 나가기","离开房间","離開房間"),">");
        pm_para(38,158,564,19,30,2,PM_INK,lobby.info.address);
        pm_para(38,230,564,18,28,4,PM_DIM,lobby.info.members);
    }
    pm_row_text(320,410,1,16,1,PM_ACCENT,room_message(lang));
}
static void room_type(unsigned down,int x,int y) {
    int cols=lobby.field==3?6:10;
    const char *keys=room_keys();
    int n=strlen(keys);
    size_t len=strlen(lobby.edit);
    if(down&1 || (y>=430 && x<165)) { room_reset_edit();return; }
    if(y>=375 && y<420) down|=x<208?512:x<410?2:8;
    if(x>=24 && x<24+cols*(592/cols) && y>=155 && y<155+52*(n/cols)) {
        lobby.key=(x-24)/(592/cols)+(y-155)/52*cols;
        down|=256;
    }
    lobby.problem=0;
    if(down&8) {
        char ip[16];
        if(lobby.field==3 && len && !room_endpoint(lobby.edit,ip)) lobby.problem=1;
        else if(lobby.field==1 && len && len<4) lobby.problem=4;
        else {
            char *out=lobby.field==1?lobby.name:lobby.field==2?lobby.password:lobby.address;
            memcpy(out,lobby.edit,len+1);
            room_reset_edit();
        }
    } else if(down&512) { if(len) lobby.edit[len-1]=0; }
    else if(down&2) lobby.shift=!lobby.shift;
    else if(down&240) {
        int delta=(down&16)?-cols:(down&32)?cols:(down&64)?-1:1;
        lobby.key=(lobby.key+n+delta)%n;
    } else if(down&256) {
        if(len<(lobby.field==1?20:lobby.field==2?32:21)) {
            lobby.edit[len]=keys[lobby.key];lobby.edit[len+1]=0;
        }
    }
}
static void room_action(struct tool_view *t,unsigned down) {
    if(!rooms_ready() || scanning) return;
    lobby.problem=0;
    if(room_active()) {
        if(down&256) { net.leave();room_refresh();t->row=0; }
    } else if(t->row==3) {
        if(lobby.found>0 && (down&192)) {
            lobby.pick=(lobby.pick+((down&64)?lobby.found-1:1))%lobby.found;
        } else if(lobby.found>0 && (down&256)) {
            struct room_peer *peer=&lobby.peers[lobby.pick];
            snprintf(lobby.address,sizeof lobby.address,"%s:%d",peer->address,peer->port);
            t->row=5;
        } else {
            atomic_store(&scan_done,0);
            scanning=!pthread_create(&scan_thread,NULL,room_scan_worker,NULL);
            if(!scanning) lobby.problem=2;
        }
    } else if(!(down&256)) return;
    else if(t->row==2 || t->row==5) { room_connect(t->row==2);t->row=0; }
    else {
        lobby.field=t->row==4?3:t->row+1;
        lobby.key=lobby.shift=0;
        strcpy(lobby.edit,lobby.field==1?lobby.name:lobby.field==2?lobby.password:lobby.address);
    }
}
