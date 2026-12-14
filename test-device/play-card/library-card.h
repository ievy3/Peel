// SPDX-License-Identifier: GPL-3.0-or-later
// Keep the keycap, label and touch area together, as in the pause footer.
void cardButton(int x,int y,int w,int h,const string& key,const string& label,bool primary=false) {
    const int cap=key.size()>1?63:25;
    const int size=primary && w>=185?21:16;
    int width=int(rnds::layoutEllipsis(rnds::utf8to32(label),{font,float(px(size))},px(w-cap-30)).width/scale);
    int left=x+std::max(9,(w-width-cap-10)/2);
    box(1,x,y,w,h,12,primary?gold:0x25262e);
    box(1,left,y+(h-24)/2,cap,24,6,primary?ink:0xe6e7ea);
    textAt(1,key,left,y+(h-18)/2,13,primary?gold:ink,cap,1);
    textAt(1,label,left+cap+10,y+(h-size-6)/2,size,primary?ink:paper,x+w-left-cap-18);
}
#include "lab-view.h"

// Included in View. Load the selected scene only while its card is open.
void playCard(const Labels& words,const Catalog& m) {
    const auto& game=m.games[m.index()];
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    auto path=m.prefs.path;
    card_record rec{};
    card_read(path.replace_extension(".play").c_str(),&rec);
    auto scene=pngFile(path.replace_extension(".pin.png"));
    bool pinned=scene.w==400 && scene.h==480;
    auto panel=[&](int s,int sx,int sy,int sw,int x,int y,int width,int height) {
        rnds::Bitmap image;
        image.w=sw; image.h=240; image.px.resize(sw*240*4);
        for (int i=0;i<240;++i)
            std::copy_n(scene.px.data()+4*((i+sy)*400+sx),4*sw,image.px.data()+4*i*sw);
        draw(s,rnds::resize(image,px(width),px(height)),px(x),px(y));
    };
    resetTitles(-1);
    if (m.lab.open) {
        labView(words,m,pinned,panel);
        int y=m.lab.page!=1 ? 223+49*m.lab.row : !m.lab.row?73:
              m.lab.row>=6?338:116+(m.lab.row-1)*42;
        auto now=ticks();
        peel_aim(&motion,71+m.lab.page*150,y,now);
        labMotion(now);
        return;
    }
    if (pinned) {
        panel(0,0,0,400,0,48,640,384);
        textAt(0,tr({"Pinned scene","기록한 장면","已记录画面","已記錄畫面"}),24,13,16,gold,275);
        textAt(0,tr({"Image only","화면 기록 전용","仅图片","僅圖片"}),314,13,15,muted,302,2);
        textAt(0,game.title,24,443,17,paper,592,1);
    } else {
        picture(0,artwork.get(m.index(),game,m.keys[m.index()]),245,83,150,28);
        textAt(0,game.title,25,264,25,paper,590,1);
        textAt(0,tr({"Pause with F, then press Y to pin both screens.","게임 중 F로 멈추고 Y로 두 화면을 기록하세요.",
                     "游戏中按 F 暂停，再按 Y 记录双屏。","遊戲中按 F 暫停，再按 Y 記錄雙螢幕。"}),16,335,17,gold,608,1);
    }
    constexpr uint32_t tile=0x24252d;
    textAt(1,tr({"Play card","플레이 카드","游玩卡片","遊玩卡片"}),24,21,21,gold,155);
    cardButton(184,12,135,48,"UP",tr({"Tools","관리","管理","管理"}));
    textAt(1,tr({"L / R   Switch game","L / R   게임 이동","L / R   切换游戏","L / R   切換遊戲"}),304,26,16,muted,310,2);
    box(1,22,72,330,250,16,tile);
    if (pinned) panel(1,40,240,320,31,80,312,234);
    else {
        picture(1,artwork.get(m.index(),game,m.keys[m.index()]),139,115,96,18);
        textAt(1,tr({"No pinned scene","기록한 장면 없음","暂无画面","暫無畫面"}),28,250,17,muted,318,1);
    }
    char total[32],last[32];
    card_time(total,sizeof total,rec.seconds);
    card_time(last,sizeof last,rec.last);
    const char* labels[]={tr({"Total time","누적 시간","累计时间","累計時間"}),
                          tr({"Last session","지난 플레이","上次游玩","上次遊玩"}),
                          tr({"Sessions","플레이 횟수","游玩次数","遊玩次數"})};
    const string values[]={total,last,std::to_string(rec.sessions)};
    for (int i=0;i<3;++i) {
        int y=72+i*86;
        box(1,366,y,252,78,14,tile);
        mark(1,384,y+11,17,i==0?MARK_CLOCK:i==1?MARK_TIME:MARK_PLAY,i==0?gold:muted);
        textAt(1,labels[i],409,y+8,15,muted,185);
        textAt(1,rec.sessions?values[i]:"—",384,y+32,24,i?paper:gold,216);
    }
    cardButton(22,330,196,49,"X",tr({"History & A/B","기록 · 비교","记录与对比","記錄與比較"}));
    cardButton(226,330,182,49,"Y",tr({"Advice","게임별 추천","游戏建议","遊戲建議"}));
    cardButton(416,330,202,49,"SELECT",tr({"Auto scale","자동 배율","动态分辨率","動態解析度"}));
    cardButton(22,388,204,68,"B",tr({"Back","뒤로","返回","返回"}));
    if (m.hasSlots()) {
        cardButton(238,388,144,68,"A",tr({"Play","실행","启动","啟動"}));
        cardButton(390,388,228,68,"START",tr({"Continue","이어하기","继续","繼續"}),true);
    } else cardButton(238,388,380,68,"A",tr({"Play","게임 실행","启动游戏","啟動遊戲"}),true);
}
