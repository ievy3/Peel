// SPDX-License-Identifier: GPL-3.0-or-later
// Settings share the pause menu's five tabs and a 640x480 logical canvas.
void settingTabs(const Labels& words,int active) {
    active=peel::settingsTab(active);
    box(1,20,12,600,44,13,0x202128);
    for(int i=0;i<DISPLAY_TABS;i++) {
        int x=20+DISPLAY_TAB_WIDTH*i;
        if(i==active) box(1,x+2,15,DISPLAY_TAB_WIDTH-4,38,10,0x523522);
        rowText(1,display_tab_title(i,words.lang),x+1,15,38,15,i==active?gold:muted,DISPLAY_TAB_WIDTH-2,1);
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
    int x=481+side(),y=205;
    rowText(0,"Peel",PEEL_EDGE,12,44,PEEL_HEADING,gold,225);
    rowText(0,tr({"Controls  /  All games","입력  /  전체 게임","输入  /  所有游戏","輸入  /  所有遊戲"}),252,12,44,17,muted,354,2);
    textAt(0,c.measuring?tr({"Measuring","측정 중","测量中","測量中"}):corrected?tr({"Calibrated","보정 적용","已校准","已校準"}):tr({"Default range","기본 범위","默认范围","預設範圍"}),30,109,18,gold,306);
    textAt(0,tr({"Left stick calibration","왼쪽 스틱 보정","左摇杆校准","左搖桿校準"}),28,148,27,paper,324);
    textAt(0,tr({"Check travel in each direction.","방향별 입력 범위를 확인하세요.","检查每个方向的行程。","檢查每個方向的行程。"}),30,213,18,muted,315);
    for(int i=0;i<2;i++) {
        Nudge left(*this,-side());
        Literal axis(*this);
        textAt(0,string(i?"Y   ":"X   ")+(c.connected?std::to_string(c.raw[i]):"—"),30+i*145,267,18,paper,143);
    }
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
    const int bar=552+2*side();
    box(0,44-side(),419,bar,11,5,0x41434d);
    if(power)box(0,44-side(),419,bar*power/100,11,std::min(5,power*2),0x79dfc2);
}
void hubView(const Labels& words,const Catalog& m) {
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    using H=Catalog::Hub;
    const peel::Text names[H::Count]={
        {"CIA installer","CIA 설치","安装 CIA","安裝 CIA"},
        {"Diagnostics","기기 및 진단","设备与诊断","裝置與診斷"},
        {"Console info","본체 정보","主机信息","主機資訊"},
        {"Game details","게임 정보","游戏详情","遊戲資訊"},
        {"Cheats","치트","金手指","金手指"},
        {"Save manager","세이브 관리","存档管理","存檔管理"}};
    const peel::Text detail[H::Count]={
        {"Review games, updates and DLC.","본편, 업데이트, DLC를 구분해서 설치합니다.","查看本体、更新和 DLC。","檢視本體、更新與 DLC。"},
#ifdef PEEL_NO_HELPER
        {"Memory, free space and stick calibration","메모리와 남은 공간을 확인하고 스틱을 보정합니다.","内存、剩余空间和摇杆校准","記憶體、剩餘空間與搖桿校準"},
#else
        {"Temperature, memory and local reports","온도와 메모리를 확인하고 진단을 내보냅니다.","温度、内存和本地报告","溫度、記憶體與本機報告"},
#endif
        {"Console name and Play Coins","본체 이름과 플레이 코인 수를 바꿉니다.","更改主机名称和游戏币数量。","變更主機名稱和遊戲幣數量。"},
        {"Version, region and compatibility","버전과 지역, 호환성 설정을 확인합니다.","版本、区域和兼容设置","版本、區域與相容設定"},
        peel::cheats::hubDetail,
        {"Back up or restore this game's saves.","게임 세이브와 상태 저장을 백업하거나 복구합니다.","备份或恢复存档。","備份或還原存檔。"}};
    static constexpr int icons[H::Count]={MARK_INSTALL,MARK_GRAPH,MARK_CONSOLE,MARK_INFO,MARK_CHEATS,MARK_SAVE};
    int i=m.tile;
    rowText(0,"Peel",PEEL_EDGE,12,44,PEEL_HEADING,gold,190);
    rowText(0,tr({"Manage","관리","管理","管理"}),230,12,44,PEEL_BODY,muted,388,2);
    mark(0,261,79,118,icons[i],gold);
    textAt(0,names[i].get(words.lang),22,217,27,paper,596,1);
    textAt(0,detail[i].get(words.lang),22,279,18,muted,596,1);
    box(0,22,357,596,76,15,0x22232b);
    textAt(0,H::needsGame(i)?m.empty()?tr({"Select a game first","게임을 먼저 선택하세요","请先选择游戏","請先選擇遊戲"}):m.games[m.index()].title:
        i==H::Installer?std::to_string(m.packages)+" CIA":tr({"Device","기기","设备","裝置"}),35,380,19,paper,570,1);
    settingTabs(words,5);
    rowText(1,tr({"Storage & device","저장 공간 및 기기","存储与设备","儲存空間與裝置"}),25,63,42,17,paper,318);
    rowText(1,tr({"L / R   Switch tab","L / R   탭 이동","L / R   切换","L / R   切換"}),350,63,42,15,muted,264,2);
    rowText(1,m.empty()?tr({"No game selected","선택한 게임 없음","未选择游戏","未選擇遊戲"}):
        tr({"This game","이 게임","当前游戏","目前遊戲"}),25,H::modsY,44,17,m.empty()?muted:paper,318);
    if(!m.empty() && !m.package() && !m.prefs.shared.root.empty())
        rowText(1,tr({"Y   Game mods","Y   게임별 모드","Y   游戏模组","Y   遊戲模組"}),H::modsX,H::modsY,44,16,muted,614-H::modsX,2);
    for(int j=0;j<H::Count;j++){
        if(!H::has(j))continue;
        int x=H::left+H::place(j)%H::cols*H::pitch,y=H::top+j/H::cols*H::step;
        bool off=H::needsGame(j) && m.empty(), focus=j==i;
        box(1,x,y,H::width,H::height,16,focus?(off?0x493322:gold):off?0x191a20:0x24252d);
        auto fg=focus?(off?gold:ink):off?0x82838d:paper;
        mark(1,x+(H::width-38)/2,y+22,38,icons[j],focus||off?fg:muted);
        rowText(1,names[j].get(words.lang),x+7,y+66,36,18,fg,H::width-14,1);
    }
    cardButton(22,424,114,46,"B",tr({"Back","뒤로","返回","返回"}));
    if(LibraryTools::helper)cardButton(144,424,174,46,"X",tr({"Installed","설치 콘텐츠","已安装内容","已安裝內容"}));
    if(LibraryTools::helper)cardButton(326,424,158,46,"SELECT",tr({"Trash","휴지통","回收站","回收筒"}));
    if(!m.empty() || !H::needsGame(i))cardButton(492,424,126,46,"A",tr({"Select","선택","选择","選擇"}));
}
