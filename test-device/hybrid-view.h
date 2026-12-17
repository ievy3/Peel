// SPDX-License-Identifier: GPL-3.0-or-later
// Settings share the pause menu's five tabs and a 640x480 logical canvas.
void settingTabs(const Labels& words,int active) {
    const peel::Text names[]={
        {"General","공통","通用","一般"},{"OpenGL ES","OpenGL ES","OpenGL ES","OpenGL ES"},
        {"System","시스템","系统","系統"},{"Controls","입력","输入","輸入"},
        {"Manage","관리","管理","管理"}};
    active=peel::settingsTab(active);
    box(1,20,12,600,44,13,0x202128);
    for(int i=0;i<DISPLAY_TABS;i++) {
        int x=20+DISPLAY_TAB_WIDTH*i;
        if(i==active) box(1,x+2,15,DISPLAY_TAB_WIDTH-4,38,10,0x523522);
        rowText(1,names[i].get(words.lang),x+1,15,38,15,i==active?gold:paper,DISPLAY_TAB_WIDTH-2,1);
    }
    auto now=ticks();
    peel_aim(&tabSlide,58+DISPLAY_TAB_WIDTH*active,0,now,animations);
    paintTabSlide(now);
}
void stickPanel(const Labels& words,const StickWizard& c) {
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    bool corrected=c.connected && c.saved && !c.measuring;
    double v[2]={};
    if(c.connected)for(int i=0;i<2;i++)v[i]=stick_scale(c.axes[i],c.raw[i],corrected)/32767.;
    double length=std::hypot(v[0],v[1]);
    int power=int(std::min(1.,length)*100+.5);
    int x=481,y=205;
    textAt(0,"Peel 3DS",28,20,21,gold,225);
    textAt(0,tr({"Controls  /  All games","입력  /  전체 게임","输入  /  所有游戏","輸入  /  所有遊戲"}),252,25,17,muted,354,2);
    textAt(0,c.measuring?tr({"Measuring","측정 중","测量中","測量中"}):corrected?tr({"Calibrated","보정 적용","已校准","已校準"}):tr({"Default range","기본 범위","默认范围","預設範圍"}),30,109,18,gold,306);
    textAt(0,tr({"Left stick calibration","왼쪽 스틱 보정","左摇杆校准","左搖桿校準"}),28,148,27,paper,324);
    textAt(0,tr({"Check travel in each direction.","방향별 입력 범위를 확인하세요.","检查每个方向的行程。","檢查每個方向的行程。"}),30,213,18,muted,315);
    for(int i=0;i<2;i++)
        textAt(0,string(i?"Y   ":"X   ")+(c.connected?std::to_string(c.raw[i]):"—"),30+i*145,267,18,paper,143);
    auto disc=[&](int a,int b,int r,uint32_t col){box(0,a-r,b-r,2*r,2*r,r,col);};
    disc(x,y,124,0x493322);disc(x,y,121,0x191a20);
    for(int i=0;i<60;i++){
        double a=6.283185307*i/60;
        disc(x+int(110*std::cos(a)),y+int(110*std::sin(a)),i%5?2:4,i%5?0x555767:gold);
    }
    disc(x,y,94,0x22232b);
    for(int i=-8;i<=8;i++){disc(x+10*i,y,1,muted);disc(x,y+i*10,1,muted);}
    auto dx=int(v[0]*79/std::max(1.,length)),dy=int(v[1]*79/std::max(1.,length));
    for(int i=0;i<=10;i++)disc(x+dx*i/10,y+dy*i/10,8,gold);
    x+=dx;y+=dy;
    disc(x,y+4,41,0x392b1d);disc(x,y,41,0xffce88);disc(x,y,38,0xffa334);
    disc(x,y,32,0xdb791b);disc(x,y,30,0xffad46);
    box(0,22,353,596,104,17,0x24252d);
    const peel::Text directions[]={{"Left","왼쪽","左","左"},{"Right","오른쪽","右","右"},
        {"Up","위","上","上"},{"Down","아래","下","下"},{"Center","중앙","中心","中心"}};
    int d=power<4?4:abs(v[0])>abs(v[1])?(v[0]<0?0:1):(v[1]<0?2:3);
    textAt(0,c.connected?directions[d].get(words.lang):tr({"Waiting for gamepad","게임패드 대기 중","等待手柄","等待控制器"}),43,373,20,paper,396);
    textAt(0,c.connected?std::to_string(power)+"%":"—",436,372,22,0x79dfc2,157,2);
    box(0,44,419,552,11,5,0x41434d);
    if(power)box(0,44,419,552*power/100,11,std::min(5,power*2),0x79dfc2);
}
void hubView(const Labels& words,const Catalog& m) {
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const peel::Text names[]={{"CIA installer","CIA 설치","安装 CIA","安裝 CIA"},
        {"Game details","게임 정보","游戏详情","遊戲資訊"},{"Cheats","치트","金手指","金手指"},
        {"Save manager","세이브 관리","存档管理","存檔管理"},{"Diagnostics","기기 및 진단","设备与诊断","裝置與診斷"},
        {"OpenDSP","홈브루 사운드","自制软件音频","自製軟體音訊"}};
    const peel::Text detail[]={{"Review games, updates and DLC.","본편, 업데이트, DLC를 구분해서 설치합니다.","查看本体、更新和 DLC。","檢視本體、更新與 DLC。"},
        {"Version, region and compatibility","버전과 지역, 호환성 설정을 확인합니다.","版本、区域和兼容设置","版本、區域與相容設定"},
        {"Enter codes or toggle a Gateway file.","코드를 직접 입력하거나 개별 치트를 켜고 끕니다.","手动添加或切换代码。","手動新增或切換代碼。"},
        {"Back up or restore this game's saves.","게임 세이브와 상태 저장을 백업하거나 복구합니다.","备份或恢复存档。","備份或還原存檔。"},
        {"Temperature, memory and local reports","온도와 메모리를 확인하고 진단을 내보냅니다.","温度、内存和本地报告","溫度、記憶體與本機報告"},
        {"Install OpenDSP without replacing existing files.","기존 파일을 유지하면서 OpenDSP를 설치합니다.","安装 OpenDSP 并保留原文件。","安裝 OpenDSP 並保留現有檔案。"}};
    static constexpr int icons[]={MARK_INSTALL,MARK_INFO,MARK_CHEATS,MARK_SAVE,MARK_GRAPH,MARK_AUDIO};
    auto local=[](int i){return i>0 && i<4;};
    int i=m.tile;
    textAt(0,"Peel 3DS",28,20,21,gold,190);
    textAt(0,tr({"Manage","관리","管理","管理"}),230,24,18,muted,375,2);
    mark(0,261,79,118,icons[i],gold);
    textAt(0,names[i].get(words.lang),22,217,27,paper,596,1);
    textAt(0,detail[i].get(words.lang),22,279,18,muted,596,1);
    box(0,22,357,596,76,15,0x22232b);
    textAt(0,local(i)?m.empty()?tr({"Select a game first","게임을 먼저 선택하세요","请先选择游戏","請先選擇遊戲"}):m.games[m.index()].title:
        i==0?std::to_string(m.games.size()-m.playable)+" CIA":tr({"Device","기기","设备","裝置"}),35,380,19,paper,570,1);
    settingTabs(words,5);
    textAt(1,tr({"L / R   Switch tab","L / R   탭 이동","L / R   切换","L / R   切換"}),28,67,15,muted,280);
    if(!m.empty() && !m.package() && !m.prefs.shared.root.empty())
        textAt(1,tr({"Y   Game mods","Y   게임별 모드","Y   游戏模组","Y   遊戲模組"}),350,65,17,gold,260,2);
    for(int j=0;j<6;j++){
        int x=22+j%3*202,y=95+j/3*160;
        bool off=local(j)&&m.empty();
        box(1,x,y,192,150,16,j==i?gold:off?0x202126:0x24252d);
        mark(1,x+76,y+17,40,icons[j],j==i?ink:off?muted:gold);
        textAt(1,names[j].get(words.lang),x+3,y+69,17,j==i?ink:off?muted:paper,186,1);
        auto scope=off?tr({"No game","게임 없음","无游戏","無遊戲"}):
            local(j)?tr({"This game","이 게임","当前游戏","目前遊戲"}):
            j==0?tr({"SD card","SD 카드","SD 卡","SD 卡"}):tr({"Device","기기","设备","裝置"});
        box(1,x+38,y+105,116,29,12,j==i?ink:0x30313a);
        textAt(1,scope,x+40,y+110,14,j==i?gold:muted,112,1);
    }
    cardButton(22,424,150,46,"B",tr({"Back","뒤로","返回","返回"}));
    cardButton(181,424,248,46,"X",tr({"Installed content","설치 콘텐츠","已安装内容","已安裝內容"}));
    if(!m.empty() || !local(i))cardButton(438,424,180,46,"A",tr({"Select","선택","选择","選擇"}),true);
}
