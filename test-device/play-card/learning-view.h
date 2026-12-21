// SPDX-License-Identifier: GPL-3.0-or-later
void learningView(const Labels& words,const Catalog& m) {
    using namespace peel::learning;
    const auto& p=m.learning;
    motion={};tabSlide={};nextTick=0;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    constexpr uint32_t tile=0x24252d,mint=0x82e2be;
    string title=tr({"Performance data","성능 학습 기록","性能记录","效能紀錄"});
    textAt(0,p.id?m.games[m.index()].title:title,23,18,21,paper,594,1);
    box(0,22,62,596,126,16,tile);
    const auto& list=p.stats.records;
    bool has=!list.empty();
    if(has) {
        const auto& r=list[p.selected];
        auto fmt=[](uint32_t v){return std::to_string(v/10)+"."+std::to_string(v%10);};
        string lead=r.code()==p.current?tr({"In use","사용 중","使用中","使用中"}):
            p.selected==p.best?tr({"Recommended","추천 설정","推荐","建議設定"}):
            tr({"Recorded","측정 기록","已记录","已記錄"});
        rowText(0,lead,42,67,42,17,gold,232);
        const char* confidence[]={tr({"Low","낮음","低","低"}),tr({"Medium","보통","中","中"}),tr({"High","높음","高","高"})};
        auto confidenceLabel=string(tr({"Confidence","신뢰도","可信度","可信度"}))+"   "+confidence[r.confidence()];
        rowText(0,confidenceLabel,298,67,42,16,r.confidence()?mint:muted,298,2);
        auto choice=[&](int i,int pos){return string(peel::options[i].choices[r.config[pos]-'0'].title.get(words.lang));};
        textAt(0,choice(0,0),41,105,33,paper,194);
        string upscale=r.config[2]=='0'?string("SGSR  ")+choice(2,2):choice(2,2);
        textAt(0,upscale,251,109,17,paper,342,2);
        textAt(0,string(tr({"Auto frame skip","자동 프레임 건너뛰기","自动跳帧","自動跳幀"}))+"   "+choice(3,6),196,142,16,muted,397,2);
        const char* labels[]={tr({"Clean runs","유효한 실행 횟수","有效运行次数","有效執行次數"}),
            tr({"Speed","게임 속도","模拟速度","模擬速度"}),tr({"Top / bottom FPS","상단 / 하단 FPS","上屏 / 下屏 FPS","上螢幕 / 下螢幕 FPS"}),
            tr({"Top / bottom holds","상단 / 하단 멈춤","上屏 / 下屏停顿","上螢幕 / 下螢幕停頓"}),
            tr({"Mean of peak temperatures","최고 온도 평균","平均峰值温度","平均峰值溫度"})};
        string values[]={std::to_string(r.count),fmt(r.mean[Record::Speed])+"%",
            fmt(r.mean[Record::Top])+" / "+fmt(r.mean[Record::Bottom]),
            std::to_string(r.mean[Record::Held])+" / "+std::to_string(r.mean[Record::BottomHeld])+" ms/min",
            r.temperatures?std::to_string(r.mean[Record::Heat])+" °C":"—"};
        auto baseline=p.comparison();
        for(int i=0;i<5;++i) {
            int y=196+i*(baseline?46:51);
            box(0,22,y,596,baseline?41:46,9,tile);
            rowText(0,labels[i],41,y,baseline?41:46,17,muted,294);
            rowText(0,values[i],336,y,baseline?41:46,18,i==1?mint:paper,257,2);
        }
        if(baseline) {
            int speed=int(r.mean[Record::Speed])-int(baseline->mean[Record::Speed]);
            int held=int(r.mean[Record::Held])-int(baseline->mean[Record::Held]);
            string deltas=string(speed<0?"-":"+")+fmt(std::abs(speed))+" %p    /    "+
                (held>0?"+":"")+std::to_string(held)+" ms/min";
            rowText(0,tr({"vs current · speed / top holds","현재 대비 · 속도 / 상단 멈춤","对比当前 · 速度 / 上屏停顿","對比目前 · 速度 / 上螢幕停頓"}),28,425,42,16,muted,298);
            rowText(0,deltas,326,425,42,17,p.selected==p.best?mint:paper,286,2);
        }
    } else {
        label(0,!p.stats.ok?tr({"Storage unavailable","저장소에 접근할 수 없습니다","无法读取","無法讀取"}):
            !p.id?tr({"Choose a game in the library","목록에서 게임을 선택하세요","请先选择游戏","請先選擇遊戲"}):
            p.stored?tr({"No matching records","현재 조건에 맞는 기록이 없습니다","没有匹配记录","沒有相符紀錄"}):
            tr({"No performance data yet","아직 학습 기록이 없습니다","暂无记录","尚無紀錄"}),0,105,22,gold,567,true);
        label(0,tr({"Play for at least 60 s at fixed resolution.","고정 배율로 60초 이상 플레이하세요.","请以固定倍率游玩至少 60 秒。","請以固定倍率遊玩至少 60 秒。"}),0,237,19,paper,575,true);
        label(0,tr({"Skip fast-forward and state loads. Quit from F.","빨리감기와 상태 불러오기 없이 F로 종료하세요.","不要快进或读即时存档，按 F 退出。","不要快轉或讀即時存檔，按 F 退出。"}),0,287,17,muted,577,true);
        label(0,tr({"Three consistent runs can qualify for a suggestion.","일관된 기록이 3회 이상이면 추천 후보가 됩니다.","三次稳定记录后可参与推荐。","三次穩定紀錄後可參與建議。"}),0,334,17,muted,580,true);
    }
    rowText(1,title,24,10,42,22,paper,321);
    char size[64];
    if(p.stats.bytes<10000)snprintf(size,sizeof size,"%zu B / 10 MB",p.stats.bytes);
    else snprintf(size,sizeof size,"%.2f / 10 MB",p.stats.bytes/1000000.);
    rowText(1,size,351,10,42,16,muted,262,2);
    box(1,22,62,596,51,11,tile);
    rowText(1,"‹",36,62,51,25,has?gold:muted,51,1);
    rowText(1,"›",554,62,51,25,has?gold:muted,51,1);
    string count=std::to_string(has?p.selected+1:0)+" / "+std::to_string(list.size());
    rowText(1,string(tr({"Matching settings","현재 조건과 일치","匹配设置","相符設定"}))+"     "+count,89,62,51,17,paper,462,1);
    const char* rows[]={tr({"Apply recommendation","추천 설정 적용","应用推荐设置","套用建議設定"}),
        tr({"Undo learned settings","학습 추천 적용 취소","撤销推荐设置","復原建議設定"}),
        tr({"Reset data for this game","이 게임 학습 기록 초기화","重置本游戏记录","重設此遊戲紀錄"}),
        tr({"Reset data for all games","전체 게임 학습 기록 초기화","重置全部游戏记录","重設全部遊戲紀錄"})};
    for(int i=0;i<4;++i) {
        int y=125+55*i;
        box(1,22,y,596,49,11,i==p.row?0x38352e:tile);
        if(i==p.row)box(1,22,y+8,5,33,2,gold);
        static constexpr int actions[]={MARK_APPLY,MARK_UNDO,MARK_ERASE,MARK_ERASE_ALL};
        mark(1,39,y+14,21,actions[i],i==p.row?gold:muted);
        rowText(1,rows[i],71,y,49,18,i==p.row?gold:paper,383);
        if(i>=2)rowText(1,std::to_string(i==2?p.stored:p.stats.total)+(i==2?" / 32":""),456,y,49,16,muted,134,2);
    }
    const char* hint=p.notice<0?tr({"Data changed or unavailable. Try again.","기록이나 설정을 확인하고 다시 시도하세요.","数据变化或不可用","資料變更或無法使用"}):
        p.notice>0?tr({"Done","완료","完成","完成"}):
        p.confirm && p.row==3?tr({"Delete learned data for every game?","모든 게임의 학습 기록을 지울까요?","清除全部游戏记录？","清除全部遊戲紀錄？"}):
        p.confirm && p.row==2?tr({"Delete learned data for this game?","이 게임의 학습 기록을 지울까요?","清除此游戏记录？","清除此遊戲紀錄？"}):
        p.confirm?tr({"Apply to this game on next launch?","다음 실행부터 이 게임에 적용할까요?","下次启动应用？","下次啟動套用？"}):
        p.row>=2?tr({"Saves, settings and manual A/B records are kept.","세이브, 게임 설정과 수동 A/B 기록은 유지됩니다.","保留存档、设置和手动对比。","保留存檔、設定和手動對比。"}):
        p.row==1?tr({"Keep later manual edits.","직접 수정한 값은 유지됩니다.","保留后续修改。","保留後續修改。"}):
        p.unstable?tr({"Repeated failures · Finish a normal session.","반복 오류 · 정상 플레이 후 종료해 주세요.","多次异常，请正常游玩并退出一次。","多次異常，請正常遊玩並退出一次。"}):
        p.blocked?tr({"Check fixed scale and review pending tests.","고정 배율과 보류 중인 측정을 확인하세요.","检查固定倍率和待确认记录。","檢查固定倍率與待確認紀錄。"}):
        p.best<0?tr({"No reliable improvement yet.","아직 확실한 개선이 확인되지 않았어요.","暂无明确改善。","尚無明確改善。"}):
        p.best!=p.selected?tr({"Use Left / Right to find the recommendation.","좌우로 추천 설정을 선택하세요.","左右选择推荐设置。","左右選擇建議設定。"}):
        tr({"Review the suggested changes on the top screen.","상단에서 추천 설정을 확인하세요.","请查看上屏推荐设置。","請查看上螢幕建議設定。"});
    label(1,hint,0,361,16,p.confirm?gold:muted,592,true);
    cardButton(22,404,195,60,"B",p.confirm?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
    if(p.enabled(m.prefs))cardButton(229,404,389,60,p.confirm && p.row>=2?"X":"A",
        p.confirm && p.row>=2?tr({"Delete","삭제","删除","刪除"}):p.confirm?tr({"Confirm","확인","确认","確認"}):tr({"Select","선택","选择","選擇"}),true);
}
