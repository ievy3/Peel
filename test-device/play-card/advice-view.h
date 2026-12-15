// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. Compare time-normalized holds, never raw totals of unequal sessions.
void adviceSummary(const Catalog& m,const Labels& words,const peel::lab::Advice& plan) {
    using namespace peel::lab;
    const auto& d=m.lab.data;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    constexpr uint32_t mint=0x82e2be,tile=0x24252d;
    bool show=plan.result!=UNTRIED;
    textAt(0,m.games[m.index()].title,24,16,21,paper,361);
    textAt(0,tr({"Play data","플레이 실측","游玩实测","遊玩實測"}),396,21,16,muted,218,2);
    box(0,22,61,596,97,16,tile);
    string title=tr({"Internal resolution","내부 해상도","内部分辨率","內部解析度"});
    string value=peel::options[0].choices[m.prefs.index(0,true)].title.get(words.lang);
    if(plan.available()) {
        const auto& opt=peel::options[plan.row];
        title=opt.name.get(words.lang);
        value=string(opt.choices[plan.from].title.get(words.lang))+"  →  "+opt.choices[plan.to].title.get(words.lang);
    }
    textAt(0,title,43,74,17,muted,548);
    textAt(0,value,42,101,27,gold,548);
    textAt(0,tr({"Per session","실행별 비교","按运行比较","依執行比較"}),30,174,16,muted,250);
    textAt(0,tr({"Original","기존 설정","原设置","原設定"}),288,174,16,paper,146,2);
    textAt(0,tr({"Trial","시험 설정","试用","試用"}),448,174,16,show?mint:muted,148,2);
    const char* names[]={tr({"Speed","게임 속도","模拟速度","模擬速度"}),
        tr({"FPS · top / bottom","상단 / 하단 FPS","上屏 / 下屏 FPS","上屏 / 下螢幕 FPS"}),
        tr({"Holds · ms/min","멈춤 시간 · ms/분","停顿 · 毫秒/分","停頓 · 毫秒/分"}),
        tr({"Main thread busy","주 스레드 사용률","主线程占用","主執行緒用量"}),
        tr({"GPU wait · ms/min","GPU 대기 · ms/분","GPU 等待 · 毫秒/分","GPU 等待 · 毫秒/分"}),
        tr({"Play time","플레이 시간","游玩时长","遊玩時間"})};
    for(int i=0;i<6;++i) {
        int y=205+i*44;
        box(0,22,y,596,40,9,tile);
        textAt(0,names[i],40,y+8,17,muted,244);
        for(int j=0;j<2;++j) {
            string prefix=j?"try.":"run.";
            auto n=[&](string k){return number(d,prefix+k);};
            auto decimal=[](long long v,string suffix="")->string {
                if(v<0)return "—";
                return to_string(v/10)+"."+to_string(v%10)+suffix;
            };
            string v="—";
            if((!j || show) && n("time")>0) {
                if(i==0)v=decimal(n("speed"),"%");
                if(i==1)v=decimal(n("fps"))+" / "+decimal(n("bottom"));
                if(i==2 || i==4) {
                    auto ms=perMinute(d,prefix,i==2?"held":"wait");
                    if(ms>=0)v=to_string(ms);
                }
                if(i==3)v=decimal(n("thread"),"%");
                if(i==5)v=to_string(n("time")/1000000)+" s";
            }
            textAt(0,v,288+j*162,y+8,17,j && show?mint:paper,146,2);
        }
    }
}
