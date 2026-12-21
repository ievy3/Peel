// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. Draw only the selected game's baseline.
void diagnosisView(const Catalog& m,const Labels& words,const peel::lab::Advice& plan) {
    using namespace peel::lab;
    const auto& d=m.lab.data;
    auto tr=[&](peel::Text s)->string{return s.get(words.lang);};
    auto n=[&](string key){return number(d,"run."+key);};
    auto f=diagnose(d,m.lab.ctx,m.prefs,plan);
    constexpr uint32_t tile=0x24252d,mint=0x82e2be;
    bool blank=f==Finding::Missing || f==Finding::Changed || f==Finding::Failed;
    bool partial=blank || f==Finding::Partial || f==Finding::Limited;
    bool audio=checkAudio(d,"run.");
    string title,help;
    switch(f) {
    case Finding::Failed:
        title=tr({"Last run failed","최근 실행 실패","上次运行失败","上次執行失敗"});
        help=tr({"Export diagnostics after the next failure.","다시 실패하면 바로 진단을 내보내세요.","再次失败后请立即导出诊断。","再次失敗後請立即匯出診斷。"});break;
    case Finding::Missing:
        title=tr({"Waiting for play data","플레이 기록이 필요해요","等待游玩记录","等待遊玩記錄"});break;
    case Finding::Changed:
        title=tr({"Settings or build changed","설정 또는 빌드 변경","设置或版本已更改","設定或版本已變更"});break;
    case Finding::Partial:
        title=tr({"Measurements only","측정값만 표시 · 재측정 필요","仅显示测量值","僅顯示測量值"});break;
    case Finding::Slow:
        title=tr({"Below target speed","목표 속도 미달","低于目标速度","低於目標速度"});break;
    case Finding::Holds:
        title=tr({"Long gaps between frames","화면 표시 지연 감지","画面出现停顿","畫面出現停頓"});break;
    case Finding::Audio:
        title=tr({"Audio output interruptions","오디오 출력 불안정","音频输出不稳定","音訊輸出不穩定"});break;
    case Finding::Both:
        title=tr({"Frame gaps and audio interruptions","화면 지연과 오디오 출력 불안정","画面停顿和音频中断","畫面停頓和音訊中斷"});break;
    case Finding::Limited:
        title=tr({"Some readings unavailable","일부 측정값 없음","部分数据不可用","部分資料無法取得"});break;
    case Finding::Stable:
        title=tr({"Speed and frame timing look steady","속도와 화면 표시 간격이 안정적이에요","速度和帧间隔稳定","速度和影格間隔穩定"});break;
    }
    if(help.empty()) {
        if(partial)help=tr({"Play for 60 s at fixed resolution, then quit from F.","고정 배율로 60초 이상 플레이한 뒤 F 메뉴에서 종료하세요.","请用固定倍率游玩 60 秒，再从 F 菜单退出。","請用固定倍率遊玩 60 秒，再從 F 選單退出。"});
        else if(audio)help=tr({"Repeat at normal speed. If it recurs, export diagnostics.","일반 속도에서 반복되면 바로 진단을 내보내세요.","请以正常速度重试，若再次发生请导出诊断。","請以正常速度重試，若再次發生請匯出診斷。"});
        else if(plan.why==RENDER)help=tr({"GPU waits may be slowing this game down.","GPU 대기가 속도 저하에 영향을 줄 수 있어요.","GPU 等待可能导致减速。","GPU 等待可能導致減速。"});
        else if(plan.why==THREAD)help=tr({"High main thread load may limit speed.","주 스레드 부하가 속도를 제한할 수 있어요.","主线程负载可能限制速度。","主執行緒負載可能限制速度。"});
        else if(plan.why==SHADERS)help=tr({"Shader waits were high. Replay the same scene.","셰이더 대기가 길었어요. 같은 장면을 다시 확인하세요.","着色器等待较长，请重试同一场景。","著色器等待較長，請重試同一場景。"});
        else if(f==Finding::Stable)help=tr({"No long gaps in the recorded session.","이번 기록에는 100ms 이상 멈춘 구간이 없어요.","未记录到超过或等于 100 ms 的停顿。","未記錄到達 100 ms 的停頓。"});
        else help=tr({"Cause unclear. Compare the same scene again.","원인 미확인 · 같은 장면에서 다시 비교하세요.","原因不明，请再次对比同一场景。","原因未明，請再次對比同一場景。"});
    }
    rowText(0,m.games[m.index()].title,24,10,42,21,paper,350);
    rowText(0,tr({"Auto diagnosis","자동 진단","自动诊断","自動診斷"}),390,10,42,17,muted,222,2);
    box(0,22,58,596,91,16,tile);
    textAt(0,title,40,69,22,partial?paper:f==Finding::Stable?mint:gold,560);
    textAt(0,help,40,108,16,muted,560);
    auto val=[&](string key,string unit="") {
        auto v=n(key);
        return blank || v<0?"—":to_string(v)+unit;
    };
    auto row=[&](int i,string label,string value,bool flag=false) {
        int y=159+i*45;
        box(0,22,y,596,41,9,tile);
        rowText(0,label,39,y,41,17,muted,307);
        rowText(0,value,350,y,41,17,flag && !blank?gold:paper,248,2);
    };
    string speed=blank || n("speed")<0?"—":to_string(n("speed")/10)+"."+to_string(n("speed")%10)+"%";
    row(0,tr({"Speed / play time","게임 속도 / 플레이 시간","速度 / 游玩时间","速度 / 遊玩時間"}),speed+"  /  "+(blank?"—":to_string(n("time")/1000000)+" s"),n("speed")>0 && n("speed")<970);
    row(1,tr({"Frame gaps ≥100 ms","화면 멈춤 (100ms 이상)","画面停顿 ≥100 ms","畫面停頓 ≥100 ms"}),val("count"),n("count")>0);
    row(2,tr({"Audio recoveries","오디오 출력 복구 횟수","音频恢复次数","音訊復原次數"}),val("recoveries"),n("recoveries")>=2);
    row(3,tr({"Audio dropped / stretched","오디오 누락 / 연장","音频丢弃 / 拉伸","音訊捨棄 / 拉伸"}),val("dropped_ms"," ms")+"  /  "+val("stretched_ms"," ms"),n("dropped_ms")>=100);
    row(4,tr({"Peak CPU / GPU","CPU / GPU 최고 온도","CPU / GPU 最高温度","CPU / GPU 最高溫度"}),val("cpu"," °C")+"  /  "+val("gpu"," °C"));
    string next=tr({"A dash means no reading","— 표시는 측정값이 없는 항목입니다","横线表示无测量值","橫線表示無測量值"});
    if(plan.available()) {
        const auto& opt=peel::options[plan.row];
        next=string(opt.name.get(words.lang))+"   "+opt.choices[plan.from].title.get(words.lang)+" → "+opt.choices[plan.to].title.get(words.lang);
    }
    textAt(0,next,26,409,19,plan.available()?gold:muted,588,1);
}
// Included inside View. Compare time-normalized holds, never raw totals of unequal sessions.
void adviceSummary(const Catalog& m,const Labels& words,const peel::lab::Advice& plan) {
    using namespace peel::lab;
    const auto& d=m.lab.data;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    constexpr uint32_t mint=0x82e2be,tile=0x24252d;
    bool show=plan.result!=UNTRIED;
    rowText(0,m.games[m.index()].title,24,10,42,21,paper,361);
    rowText(0,tr({"Play data","플레이 실측","游玩实测","遊玩實測"}),396,10,42,16,muted,218,2);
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
        rowText(0,names[i],40,y,40,17,muted,244);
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
            rowText(0,v,288+j*162,y,40,17,j && show?mint:paper,146,2);
        }
    }
}
