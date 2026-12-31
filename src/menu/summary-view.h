// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. The diagram shows the saved range, not a live GPU gauge.
void scaleDiagram(const Catalog& m,const Labels& words,int mode,bool available) {
    using namespace peel::lab;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    constexpr uint32_t mint=0x82e2be,tile=0x22232b;
    const int effective=available?mode:0;
    const auto last=number(m.lab.data,"run.scale");
    rowText(0,m.games[m.index()].title,24,11,39,21,paper,376);
    {
        Nudge right(*this,side());
        box(0,414,11,203,39,12,0x163831);
        mark(0,432,20,20,MARK_AUTO,mint);
        rowText(0,tr(modeTitles[effective]),456,11,39,17,mint,151,1);
    }
    box(0,22,64,596,269,20,tile);
    // Hinge and two LCDs in their native aspect ratios.
    box(0,68,189,161,17,6,0x555767);
    box(0,41,79,216,116,15,0x42444e);
    box(0,44,82,210,110,13,0x18191f);
    box(0,61,85,175,104,7,0x392b1d);
    box(0,41,201,216,117,15,0x42444e);
    box(0,44,204,210,111,13,0x18191f);
    box(0,79,208,139,104,7,0x163831);
    box(0,52,256,19,6,1,muted); box(0,59,249,6,19,1,muted);
    box(0,225,260,8,8,4,gold); box(0,237,251,8,8,4,mint);
    for (int i=0;i<2;++i) {
        int y=i?212:89;
        uint32_t color=i?mint:gold;
        const int ceiling=autoCeiling(m.prefs,i!=0);
        const string maximum=peel::options[0].choices[ceiling].title.get(words.lang);
        const bool automatic=effective==2 || (i && effective==1);
        const int floor=std::min(ceiling,i?(m.prefs.index(peel::rendererRow,true)?0:bottomMinimum(m.prefs)):topMinimum(m.prefs));
        const bool variable=automatic && ceiling>floor;
        const string low=peel::options[0].choices[floor].title.get(words.lang);
        int index=i?peel::graphicsRow+2:0;
        string fixed=automatic?maximum:peel::options[index].choices[m.prefs.index(index,!i)].title.get(words.lang);
        mark(0,132,y+30,33,i?MARK_BOTTOM:MARK_RESOLUTION,color);
        textAt(0,i?tr({"Bottom","하단 화면","下屏","下螢幕"}):tr({"Top 3D","상단 3D","上屏 3D","上螢幕 3D"}),282,y,16,muted,270);
        textAt(0,variable?maximum+"  ↔  "+low:fixed,280,y+22,27,color,320);
        if (!variable) {
            textAt(0,tr({"Fixed","고정","固定","固定"}),282,y+67,15,muted,290);
            continue;
        }
        const int minimum=12*(3+floor)/(3+ceiling);
        for (int j=0;j<12;++j) {
            int x=282+26*j;
            box(0,x,y+71,22,10,3,j>=minimum?0x585966:color);
            if (j>=minimum) box(0,x+2,y+73,18,6,2,tile);
        }
    }
    rowText(0,tr({"Last session","최근 실행","最近运行","最近執行"}),24,344,40,16,muted,224);
    if (last>=0 && (last&1)) {
        string stats=tr({"Changes","배율 전환","切换次数","切換次數"});
        rowText(0,stats+"   "+to_string(scale_changes(unsigned(last))),329,344,40,17,paper,285,2);
    }
    string result=last<0?tr({"No auto scale record","자동 배율 기록 없음","暂无自动记录","暫無自動記錄"}):
        !(last&1) || (last&16)?tr({"Unsupported • Fixed","미지원  ·  고정 배율 유지","不支持 · 固定","不支援 · 固定"}):
        (last&192)==192?tr({"Both screens scaled down","두 화면 모두 배율 낮춤","双屏倍率均有降低","雙螢幕倍率均有降低"}):
        (last&128)?tr({"Top 3D scaled down","상단 3D만 배율 낮춤","仅上屏 3D 倍率降低","僅上螢幕 3D 倍率降低"}):
        (last&64)?tr({"Bottom scaled down","하단만 배율 낮춤","下屏倍率降低","下螢幕倍率降低"}):
        !(last&2)?tr({"No independent bottom target detected","독립 하단 버퍼 미확인","未检测到独立下屏","未偵測到獨立下螢幕"}):
        tr({"Stayed at the selected scale","설정한 배율 유지","保持所选倍率","維持所選倍率"});
    textAt(0,result,24,390,22,paper,590);
    textAt(0,tr({"Diagram shows next launch settings","그림은 다음 실행에 사용할 배율 범위입니다","图示为下次启动设置","圖示為下次啟動設定"}),25,439,15,muted,585);
}

void performanceSummary(const Labels& words,const Catalog& m) {
    using namespace peel::lab;
    const auto& c=m.lab;
    const auto& d=c.data;
    const bool advice=c.page==2;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    auto value=[&](int side,string key) {
        return advice?median(d,side,key):number(d,string(side?"run.":"prev.")+key);
    };
    auto fmt=[](long long n,int divisor,const char* unit)->string {
        if (n<0) return "—";
        char buf[48];
        snprintf(buf,sizeof buf,"%.1f%s",double(n)/divisor,unit);
        return buf;
    };
    constexpr uint32_t mint=0x82e2be,tile=0x22232b;
    auto a=value(0,"held"),b=value(1,"held");
    const bool pair=a>=0 && b>=0;
    rowText(0,m.games[m.index()].title,24,10,42,21,paper,355);
    rowText(0,advice?tr({"A/B medians","A/B 중앙값","A/B 中位数","A/B 中位數"}):
        tr({"Latest session","최근 실행","最近运行","最近執行"}),380,10,42,16,muted,236,2);
    box(0,22,62,596,186,18,tile);
    if (advice && !pair) {
        mark(0,46,86,24,MARK_COMPARE,gold);
        rowText(0,tr({"Tests for this title","이 게임의 측정 진행도","本游戏测试进度","本遊戲測試進度"}),83,78,40,20,paper,492);
        for (int i=0;i<2;++i) {
            int y=138+i*52,n=countRuns(d,i);
            rowText(0,i?"B":"A",48,y-10,38,19,paper,52);
            for (int j=0;j<3;++j) box(0,96+j*139,y,131,18,6,j<n?(i?mint:gold):0x41434d);
            rowText(0,to_string(n)+" / 3",515,y-10,38,19,paper,77,2);
        }
    } else {
        mark(0,42,82,22,MARK_TIME,gold);
        rowText(0,tr({"Held for 100 ms or longer","100ms 이상 멈춘 시간","停顿 ≥100 ms","停頓 ≥100 ms"}),75,73,40,17,muted,510);
        string headline=fmt(b,1000," ms");
        uint32_t color=paper;
        if (advice && a>0 && b!=a) {
            headline=fmt(std::abs(b-a)*1000/a,10,"% ")+(b<a?
                tr({"less","감소","减少","減少"}):tr({"more","증가","增加","增加"}));
            color=b<a?mint:gold;
        }
        textAt(0,headline,42,111,33,color,545);
        if (advice) {
            long long peak=std::max(1LL,std::max(a,b));
            for (int i=0;i<2;++i) {
                int y=171+i*35;
                long long n=i?b:a;
                rowText(0,i?"B":"A",46,y-6,35,17,paper,28);
                box(0,79,y+6,351,11,5,0x41434d);
                if (n>0) box(0,79,y+6,std::max(8,int(n*351/peak)),11,5,i?mint:gold);
                rowText(0,fmt(n,1000," ms"),435,y-6,35,17,paper,162,2);
            }
        } else {
            string prev=tr({"Previous","이전 실행","上次","上次"});
            textAt(0,prev+"   "+fmt(a,1000," ms"),45,174,17,muted,536);
            textAt(0,tr({"Session length","표시 시간","显示时长","顯示時間"})+string("   ")+fmt(value(1,"time"),1000000," s"),45,207,16,paper,530);
        }
    }
    for (int i=0;i<2;++i) {
        int x=i?326:22-this->side();
        box(0,x,260,292+this->side(),103,15,tile);
        mark(0,x+17,277,22,i?MARK_FPS:MARK_SPEED,i?gold:mint);
        string title=i?tr({"Display FPS","표시 FPS","显示帧率","顯示幀率"}):
                       tr({"Emulation speed","게임 속도","模拟速度","模擬速度"});
        Literal test(*this);
        rowText(0,(advice?"B   ":"")+title,x+49,267,42,17,muted,231);
        auto key=i?"fps":"speed";
        auto old=value(0,key),latest=value(1,key);
        rowText(0,fmt(latest,10,i?"":"%"),x+18,302,44,26,paper,154);
        if (old>=0 && latest>=0) {
            string delta=old==latest?tr({"Stable","유지","持平","持平"}):
                (latest<old?"−":"+")+fmt(std::abs(latest-old),10,i?"":"%p");
            box(0,x+169,308,105,32,10,latest<old?0x49331e:0x163831);
            rowText(0,delta,x+172,308,32,15,latest<old?gold:mint,99,1);
        }
    }
    if (advice && c.ready()) {
        string scale;
        for (auto k:{"A","B"}) {
            if (!scale.empty()) scale+="    →    ";
            scale+=peel::options[0].choices[c.get(k)[0]-'0'].title.get(words.lang);
        }
        rowText(0,tr({"Internal resolution","내부 해상도","内部分辨率","內部解析度"}),26,376,40,17,muted,232);
        rowText(0,scale,240,376,40,21,paper,374,2);
    } else {
        textAt(0,advice?tr({"Save A and edit B to begin.","기준 A를 저장하고 B를 조정하세요.","先保存 A 并编辑 B。","先儲存 A 並編輯 B。"}):
            tr({"A dash means no measurement.","— 는 측정 기록이 없다는 뜻입니다.","— 表示未测量。","— 表示未測量。"}),26,386,16,muted,590);
    }
    textAt(0,advice?tr({"Goal • 30% less held time without slowing down","추천 기준  ·  멈춤 30% 감소와 속도 유지","目标 · 停顿减少 30% 且速度不降","目標 · 停頓減少 30% 且速度不降"}):
        tr({"Y   View all eight measurements","Y   전체 측정값 보기","Y   查看全部数据","Y   查看全部資料"}),26,432,16,gold,586);
}
