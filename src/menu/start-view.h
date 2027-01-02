// SPDX-License-Identifier: GPL-3.0-or-later
// Included in View. START opens a preview. A offers Quick Resume only for opted-in games.
void startView(const Labels& words,const Catalog& m) {
    resetTitles(-1);
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    header(0);
    if (m.welcome) {
        const int p=m.guidePage;
        const char* tabs[]={
            tr({"Library","게임 목록","游戏库","遊戲庫"}),
            tr({"Controls","조작 설정","按键设置","按鍵設定"}),
            tr({"In game","게임 중","游戏中","遊戲中"})};
        const char* heads[]={
            tr({"Welcome to Peel","Peel 시작하기","欢迎使用 Peel","歡迎使用 Peel"}),
            tr({"Set up your controls","내 손에 맞는 버튼 배치","自定义按键布局","自訂按鍵配置"}),
            tr({"Save and pick up later","저장하고 이어하기","保存并继续游戏","儲存並繼續遊戲"})};
        const char* hints[]={
            tr({"Select a game on the top screen.","상단 화면에서 게임을 선택하세요.","在上屏选择游戏。","在上螢幕選擇遊戲。"}),
            tr({"Choose Button mapping in Controls.","입력 탭에서 버튼 배치를 선택하세요.","在输入中选择按键映射。","在輸入中選擇按鍵對應。"}),
            tr({"Keep a regular in-game save, too.","게임 자체 저장 기능도 함께 사용하세요.","也请使用游戏自带的保存功能。","也請使用遊戲內建的存檔功能。"})};
        struct Tip {const char* key;const char* text;};
        Tip tips[][4]={
            {{"A",tr({"Play the selected game","선택한 게임 실행","启动所选游戏","啟動選取的遊戲"})},
             {"SELECT",tr({"Find a game by name","게임 이름 검색","按名称搜索游戏","依名稱搜尋遊戲"})},
             {"F",tr({"Open the play card and check performance","플레이 카드에서 기록과 성능 확인","打开游玩卡片查看性能","開啟遊玩卡片查看效能"})},
             {"F  →  ↓",tr({"Choose Rename game in Game tools","게임 도구에서 게임 이름 변경 선택","在游戏工具中选择重命名游戏","在遊戲工具中選擇重新命名遊戲"})}},
            {{"X",tr({"Open settings from the library","게임 목록에서 설정 열기","从游戏库打开设置","從遊戲庫開啟設定"})},
             {"Y",tr({"Choose this game or all games","이 게임 또는 전체 게임 선택","选择当前游戏或全部游戏","選擇目前遊戲或全部遊戲"})},
             {"A",tr({"Edit a button or swap the stick and D-pad","버튼 변경 또는 스틱과 십자키 교체","修改按键或交换摇杆与十字键","修改按鍵或交換搖桿與十字鍵"})},
             {"START",tr({"Apply the layout. B cancels.","배치 적용 · B로 취소","应用布局。按 B 取消。","套用配置。按 B 取消。"})}},
            {{"F",tr({"Pause and choose Save or Load","일시정지 후 저장 또는 불러오기 선택","暂停并选择保存或读取","暫停並選擇儲存或讀取"})},
             {"←  →",tr({"Select one of five slots","슬롯 5개 중 하나 선택","选择五个存档位之一","選擇五個存檔位之一"})},
             {"A × 2",tr({"Confirm the selected action","두 번 눌러 저장 또는 불러오기 확정","按两次确认操作","按兩次確認操作"})},
             {"START",tr({"Preview saved states in the library","게임 목록에서 저장된 상태 미리보기","在游戏库预览已保存的存档","在遊戲庫預覽已儲存的存檔"})}}
        };
        if(touch) {
            // Without buttons the first page is about the pictures of the games.
            const Tip taps[]={
                {tr({"2 taps","두 번 누름","点两次","點兩次"}),tr({"Play the game you tap","누른 게임 실행","启动点选的游戏","啟動點選的遊戲"})},
                {tr({"Hold","길게 누름","长按","長按"}),tr({"Open the play card with records and tools","기록과 도구가 있는 플레이 카드 열기","打开含记录与工具的游玩卡片","開啟含紀錄與工具的遊玩卡片"})},
                {tr({"Swipe","옆으로 밀기","滑动","滑動"}),tr({"Turn the pages of the library","게임 목록 페이지 넘기기","翻动游戏库页面","翻動遊戲庫頁面"})},
#ifdef PEEL_GAME_FOLDERS
                {tr({"SCREEN","화면","SCREEN","SCREEN"}),tr({"Game folders, screen layout, GPU driver","게임 폴더, 화면 배치, GPU 드라이버","游戏文件夹、屏幕布局、GPU 驱动","遊戲資料夾、螢幕配置、GPU 驅動"})}};
#else
                {tr({"SCREEN","화면","SCREEN","SCREEN"}),tr({"Screen layout, touch buttons, GPU driver","화면 배치와 터치 버튼, GPU 드라이버","屏幕布局、触摸按键、GPU 驱动","螢幕配置、觸控按鍵、GPU 驅動"})}};
#endif
            std::copy(taps,taps+4,tips[0]);
            const char* keys[]={tr({"Settings","설정","设置","設定"}),tr({"This game","게임별 설정","游戏设置","遊戲設定"}),
                tr({"Tap","누름","点按","點按"}),tr({"Apply","적용","应用","套用"})};
            for(int i=0;i<4;++i)tips[1][i].key=keys[i];
            tips[1][3].text=tr({"Use the new layout","바꾼 배치 저장","使用新布局","使用新配置"});
            tips[2][1].key=tr({"Tap","누름","点按","點按"});
            tips[2][2].key=taps[0].key;
            tips[2][3].key=tr({"Save slots","저장 슬롯","存档位","存檔位"});
        }
        if(!p && !logo.empty())picture(0,logo,264,102,112,25);
        else {
            box(0,264,102,112,112,26,0x493322);
            mark(0,286,124,68,!p?MARK_LIBRARY:p==1?MARK_MAPPING:MARK_SAVE,gold);
        }
        textAt(0,heads[p],PEEL_EDGE,247,30,paper,PEEL_INNER,1);
        textAt(0,hints[p],PEEL_EDGE,303,PEEL_ROW,muted,PEEL_INNER,1);
        for(int i=0;i<3;++i)box(0,278+i*32,371,22,5,2,i==p?gold:0x393a44);
        rowText(1,tr({"Quick guide","빠른 안내","快速指南","快速指南"}),PEEL_EDGE,12,44,PEEL_HEADING,paper,444);
        rowText(1,std::to_string(p+1)+" / 3",500,12,44,PEEL_BODY,muted,118,2);
        for(int i=0;i<3;++i){
            int x=PEEL_EDGE+i*202;
            box(1,x,68,192,48,12,i==p?0x493322:0x24252d);
            rowText(1,tabs[i],x,68,48,PEEL_ROW,i==p?gold:muted,192,1);
        }
        for(int i=0;i<4;++i){
            int y=132+i*64;
            box(1,PEEL_EDGE,y,PEEL_INNER,56,PEEL_GAP,0x24252d);
            box(1,34,y+10,100,36,9,0x393a44);
            rowText(1,tips[p][i].key,34,y,56,PEEL_HINT,gold,100,1);
            rowText(1,tips[p][i].text,152,y,56,PEEL_ROW,paper,450);
        }
        box(1,22,398,88,60,12,0x25262e);
        box(1,530,398,88,60,12,0x25262e);
        rowText(1,touch?"‹":"L",22,398,60,18,paper,88,1);
        rowText(1,touch?"›":"R",530,398,60,18,paper,88,1);
        cardButton(122,398,396,60,"A",m.credits?tr({"Back","뒤로","返回","返回"}):
            tr({"Open library","게임 목록 열기","打开游戏库","開啟遊戲庫"}),true);
        return;
    }
    const auto& info=m.slots.item[m.resume];
    slot_picture pic{};
    bool image=slot_picture_read(&info,&pic);
    bool mismatch=image && int(pic.mode)!=(peel::lab::scaleReady(m.prefs)?peel::lab::scaleMode(m.prefs):0);
    if (image) {
        draw(0,rnds::resize(Catalog::previewImage(pic),px(488),px(294)),px(76),px(83));
    } else {
        picture(0,artwork.get(m.index(),m.games[m.index()],m.keys[m.index()]),245,124,150,26);
        label(0,info.bytes?tr({"No preview","미리보기 없음","无预览","無預覽"}):tr({"Empty slot","빈 슬롯","空存档位","空存檔位"}),0,305,20,muted,530,true);
    }
    titleBlock(m.games[m.index()].title,422,584,PEEL_HEADING);
    mark(1,25,28,23,MARK_RESUME,gold);
    rowText(1,tr({"Continue","이어하기","继续","繼續"}),60,16,47,23,paper,330);
    rowText(1,tr({"Left / Right   Slot","좌우   슬롯 선택","左右选择存档位","左右選擇存檔位"}),352,16,47,15,muted,260,2);
    for (int i=0;i<SLOT_COUNT;i++) {
        int x=22+i*120;
        const auto& slot=m.slots.item[i];
        auto color=m.resume==i?ink:paper;
        box(1,x,78,115,132,13,m.resume==i?gold:0x272831);
        rowText(1,std::to_string(i+1),x+9,78,31,16,color,65);
        if(i==m.slots.latest)mark(1,x+83,85,17,MARK_CLOCK,m.resume==i?ink:gold);
        if(!m.tiles[i].empty())draw(1,rnds::resize(m.tiles[i],px(100),px(60)),px(x+7),px(110));
        else if(slot.bytes)mark(1,x+45,128,24,MARK_SAVE,m.resume==i?ink:muted);
        else box(1,x+9,110,97,60,9,0x222328);
        string stamp=slot.date;
        rowText(1,stamp.size()==16?stamp.substr(5):"—",x+4,170,40,14,color,107,1);
    }
    label(1,info.bytes?info.date:tr({"Empty slot","빈 슬롯","空存档位","空存檔位"}),0,227,23,gold,570,true);
    if (image) label(1,peel::lab::modeTitles[pic.mode].get(words.lang),0,271,17,muted,575,true);
    label(1,mismatch?tr({"Uses the saved scale mode for this session.","이번 실행에만 저장 당시 배율 모드를 적용합니다.","本次启动将使用保存时的缩放模式。","本次啟動將使用儲存時的縮放模式。"}):
        tr({"Use the same game version and settings.","저장 당시의 게임 버전과 설정을 사용하세요.","请使用相同版本和设置。","請使用相同版本和設定。"}),0,321,17,paper,582,true);
    cardButton(22,388,198,68,"B",tr({"Back","뒤로","返回","返回"}));
    if (info.bytes) cardButton(238,388,380,68,"A",tr({"Load state","불러오기","读取存档","讀取存檔"}),true);
}
