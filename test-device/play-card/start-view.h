// SPDX-License-Identifier: GPL-3.0-or-later
// Included in View. START opens a preview. A offers Quick Resume only for opted-in games.
void startView(const Labels& words,const Catalog& m) {
    resetTitles(-1);
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    header(0);
    if (m.welcome) {
        picture(0,logo,259,103,122,22);
        label(0,tr({"Welcome to Peel 3DS","Peel 3DS에 오신 것을 환영합니다","欢迎使用 Peel 3DS","歡迎使用 Peel 3DS"}),0,253,30,paper,600,true);
        label(0,tr({"Your games, on both screens","두 화면으로 즐기는 게임","双屏游戏库","雙螢幕遊戲庫"}),0,314,18,gold,570,true);
        textAt(1,tr({"Quick guide","빠른 안내","快速指南","快速指南"}),26,22,23,paper,580);
        const char* keys[]={"F","X","START","F"};
        const char* tips[]={
            tr({"Library · Play card, stats and advice","게임 목록 · 플레이 카드, 기록과 추천","游戏库 · 游玩卡片与建议","遊戲庫 · 遊玩卡片與建議"}),
            tr({"Settings · Y for this game","설정 · Y로 이 게임만 설정","设置 · Y 单独设置","設定 · Y 單獨設定"}),
            tr({"Library · Continue from a saved slot","게임 목록 · 저장한 슬롯에서 이어하기","游戏库 · 从存档继续","遊戲庫 · 從存檔繼續"}),
            tr({"In game · Pause, save or load with ← →","게임 중 · 일시정지 후 좌우로 슬롯 선택","游戏内 · 暂停后左右选存档位","遊戲中 · 暫停後左右選存檔位"})};
        for (int i=0;i<4;i++) {
            box(1,22,75+i*74,596,63,13,0x24252d);
            textAt(1,keys[i],28,94+i*74,17,gold,95,1);
            textAt(1,tips[i],132,94+i*74,17,paper,465);
        }
        cardButton(22,388,596,68,"A",tr({"Open library","게임 목록 열기","打开游戏库","開啟遊戲庫"}),true);
        return;
    }
    const auto& info=m.slots.item[m.resume];
    slot_picture pic{};
    bool image=slot_picture_read(&info,&pic);
    bool mismatch=image && int(pic.mode)!=(peel::lab::scaleReady(m.prefs)?peel::lab::scaleMode(m.prefs):0);
    if (image) {
        rnds::Bitmap b;
        b.w=SLOT_W; b.h=SLOT_H; b.px.resize(SLOT_W*SLOT_H*4);
        for (int i=0;i<SLOT_W*SLOT_H;i++) {
            uint32_t p=pic.pixels[i];
            b.px[4*i]=p>>16; b.px[4*i+1]=p>>8; b.px[4*i+2]=p; b.px[4*i+3]=255;
        }
        draw(0,rnds::resize(b,px(488),px(294)),px(76),px(83));
    } else {
        picture(0,artwork.get(m.index(),m.games[m.index()],m.keys[m.index()]),245,124,150,26);
        label(0,info.bytes?tr({"No preview","미리보기 없음","无预览","無預覽"}):tr({"Empty slot","빈 슬롯","空存档位","空存檔位"}),0,305,20,muted,530,true);
    }
    label(0,m.games[m.index()].title,0,404,21,paper,584,true);
    mark(1,25,28,23,MARK_RESUME,gold);
    textAt(1,tr({"Continue","이어하기","继续","繼續"}),60,23,23,paper,330);
    textAt(1,tr({"Left / Right   Slot","좌우   슬롯 선택","左右选择存档位","左右選擇存檔位"}),352,29,15,muted,260,2);
    for (int i=0;i<SLOT_COUNT;i++) {
        box(1,22+i*120,96,115,80,14,m.resume==i?gold:0x272831);
        textAt(1,std::to_string(i+1),22+i*120,112,22,m.resume==i?ink:paper,115,1);
        if (m.slots.item[i].bytes) box(1,66+i*120,151,27,5,2,m.resume==i?ink:gold);
    }
    label(1,info.bytes?info.date:tr({"Empty slot","빈 슬롯","空存档位","空存檔位"}),0,212,23,gold,570,true);
    if (image) label(1,peel::lab::modeTitles[pic.mode].get(words.lang),0,257,17,muted,575,true);
    label(1,mismatch?tr({"Match the saved Auto scale mode first","저장할 때의 자동 배율로 변경하세요","请先匹配动态分辨率","請先匹配動態解析度"}):
        tr({"Use the same game version and settings.","저장 당시의 게임 버전과 설정을 사용하세요.","请使用相同版本和设置。","請使用相同版本和設定。"}),0,321,17,paper,582,true);
    cardButton(22,388,198,68,"B",tr({"Back","뒤로","返回","返回"}));
    if (info.bytes && !mismatch) cardButton(238,388,380,68,"A",tr({"Load state","불러오기","读取存档","讀取存檔"}),true);
}
