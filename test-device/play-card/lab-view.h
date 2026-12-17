#include "summary-view.h"
#include "advice-view.h"
// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. The picture is a fit preview, never a simulation of GPU quality.
template<class Panel>
void labView(const Labels& words,const Catalog& m,bool pinned,Panel panel) {
    using namespace peel::lab;
    const auto& c=m.lab;
    const auto& d=c.data;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    auto fmt=[](long long x,int divisor,const char* unit="") -> string {
        if (x<0) return "—";
        char text[64];
        snprintf(text,sizeof text,divisor==1?"%.0f%s":"%.1f%s",double(x)/divisor,unit);
        return text;
    };
    constexpr uint32_t tile=0x24252d,mint=0x82e2be;
    const char* tabs[]={tr({"History","실행 기록","运行记录","執行記錄"}),
        tr({"Compare","설정 비교","设置对比","設定比較"}),tr({"Advice","게임별 추천","游戏建议","遊戲建議"}),
        tr({"Auto scale","자동 배율","动态分辨率","動態解析度"})};
    static constexpr int tabMarks[]={MARK_CLOCK,MARK_COMPARE,MARK_ADVICE,MARK_AUTO};
    for (int i=0;i<4;++i) {
        box(1,20+150*i,12,148,46,12,c.page==i?0x523522:tile);
        mark(1,31+150*i,25,20,tabMarks[i],c.page==i?gold:muted);
        textAt(1,tabs[i],54+150*i,23,17,c.page==i?gold:paper,109,1);
    }
    auto line=[&](int y,string text,bool accent=false) {
        textAt(1,text,22,y,accent?20:17,accent?gold:paper,596,1);
    };
    auto button=[&](int i,string text,bool enabled=true) {
        int h=c.page==1?39:49,y=(c.page==1?66:212)+h*i;
        bool on=c.row==i;
        box(1,20,y,600,h-3,10,on?(enabled?gold:0x45444a):tile);
        textAt(1,text,35,y+(h-25)/2,18,!enabled?muted:on?ink:paper,570,1);
    };
    auto status=decision(d,c.ctx);
    auto current=snapshot(m.prefs);
    auto active=slot(d,current);
    string hint;
    int automatic=scaleMode(m.prefs);
    if (c.page==3) {
        const bool available=scaleReady(m.prefs);
        scaleDiagram(m,words,automatic,available);
        line(77,tr({"Dynamic resolution","동적 듀얼스크린 해상도","双屏动态分辨率","雙螢幕動態解析度"}),true);
        const peel::Text tips[]={
            {"Use the existing top and bottom settings.","지정해 둔 상단과 하단 배율을 그대로 사용합니다.","使用当前双屏设置。","使用目前雙螢幕設定。"},
            {"Keep the top at 1×. The bottom can drop to 0.75×.","상단은 1배로 유지하고 하단만 0.75배까지 낮춥니다.","上屏保持 1×，下屏可降至 0.75×。","上螢幕保持 1×，下螢幕可降至 0.75×。"},
            {"Lower the bottom first, then the top 3D scene.","하단부터 낮추고 필요할 때 상단 3D 장면도 낮춥니다.","先降低下屏，再降低上屏 3D 画面。","先降低下螢幕，再降低上螢幕 3D 畫面。"}};
        line(119,available?tr(tips[c.row]):tr({"Auto scale needs 1× internal resolution.","자동 배율을 쓰려면 내부 해상도를 1배로 바꾸세요.","自动模式需要 1× 内部分辨率。","自動模式需要 1× 內部解析度。"}));
        line(156,c.row && available?tr({"Fixed mode enables A/B tests.","A/B 측정은 고정 배율에서 사용할 수 있습니다.","固定模式可进行 A/B 测试。","固定模式可進行 A/B 測試。"}):
            tr({"Change the mode here or in Quick settings.","게임 중 빠른 설정에서도 바꿀 수 있습니다.","游戏中也可在快捷设置更改。","遊戲中也可在快速設定更改。"}));
        for (int i=0;i<3;++i) {
            int y=212+i*49;
            bool on=c.row==i, enabled=available || !i;
            box(1,20,y,600,46,11,on?gold:tile);
            if (on) box(1,22,y+2,596,42,9,0x3c2c21);
            static constexpr int scaleIcons[]={MARK_LOCK,MARK_LOWER_AUTO,MARK_DUAL_AUTO};
            mark(1,38,y+12,21,scaleIcons[i],on?gold:muted);
            textAt(1,tr(modeTitles[i]),71,y+10,18,on?gold:enabled?paper:muted,278);
            if (i==automatic) {
                bool dormant=i && !available;
                box(1,487,y+7,117,32,9,dormant?0x42434b:0x163e35);
                textAt(1,dormant?tr({"Inactive","일시 중지","暂停","暫停"}):tr({"Saved","저장됨","已保存","已儲存"}),487,y+12,15,dormant?paper:mint,117,1);
            }
        }
        hint=c.row==automatic && (available || !c.row)?
            tr({"Saved for this game","이 게임에 저장된 설정입니다","本游戏已保存","本遊戲已儲存"}):
            tr({"This game only • Next launch","이 게임에만 다음 실행부터 적용","仅本游戏 · 下次启动","僅此遊戲 · 下次啟動"});
    }
    bool guided=c.guided(m.prefs);
    auto plan=guided?advise(d,c.ctx,m.prefs):Advice{};
    bool autoReport=m.prefs.diagnostics() && (c.page==0 || c.page==2) &&
        (c.details?c.diagnosis:guided && !c.confirm && plan.result==UNTRIED);
    if(autoReport)diagnosisView(m,words,plan);
    else if(guided && !c.details)adviceSummary(m,words,plan);
    else if ((c.page==0 || c.page==2) && !c.details) performanceSummary(words,m);
    if ((c.page==0 || c.page==2) && c.details && !autoReport) {
        bool advice=c.page==2 && !guided;
        textAt(0,m.games[m.index()].title,26,17,22,paper,588,1);
        const char* labels[]={tr({"Display time","표시 시간","显示时长","顯示時間"}),
            tr({"Holds ≥100 ms","100ms 이상 멈춤","停顿 ≥100 ms","停頓 ≥100 ms"}),
            tr({"Total held","멈춘 시간 합계","停顿总时长","停頓總時間"}),
            tr({"Longest gap","최장 표시 간격","最长间隔","最長間隔"}),
            tr({"Displayed FPS","표시 FPS","显示 FPS","顯示 FPS"}),
            tr({"Emulation speed","에뮬레이션 속도","模拟速度","模擬速度"}),
            tr({"To first frame","첫 화면까지","首帧加载","首幀載入"}),
            tr({"Shader waits","셰이더 대기","着色器等待","著色器等待"})};
        const char* keys[]={"time","count","held","worst","fps","speed","load","shader"};
        const int scales[]={1000000,1,1000,1000,10,10,1000000,1000};
        const char* units[]={" s",""," ms"," ms","","%"," s"," ms"};
        const char* moreLabels[]={
            tr({"Top FPS","상단 표시 FPS","上屏帧率","上螢幕幀率"}),
            tr({"Bottom FPS","하단 표시 FPS","下屏帧率","下螢幕幀率"}),
            tr({"Bottom holds","하단 멈춤 합계","下屏停顿","下螢幕停頓"}),
            tr({"Poll → top flip","입력 감지 → 상단 표시","读取输入到上屏","讀取輸入到上螢幕"}),
            tr({"Peak CPU","CPU 최고 온도","CPU 最高温度","CPU 最高溫度"}),
            tr({"Peak GPU","GPU 최고 온도","GPU 最高温度","GPU 最高溫度"}),
            tr({"Bottom reuse","하단 재사용률","下屏复用率","下螢幕重用率"}),
            tr({"GPU wait","GPU 대기","GPU 等待","GPU 等待"})};
        const char* moreKeys[]={"fps","bottom","bottomheld","latency","cpu","gpu","reuse","wait"};
        const int moreScales[]={10,10,1000,1000,1,1,10,1000};
        const char* moreUnits[]={"",""," ms"," ms"," °C"," °C","%"," ms"};
        textAt(0,advice?tr({"Median","중앙값","中位数","中位數"}):tr({"Session","실행별 기록","记录","記錄"}),36,65,17,muted,212);
        for (int j=0;j<2;++j) {
            string title=advice?string(j?"B    ":"A    ")+to_string(countRuns(d,j))+"/3":
                j?tr({"Latest","최근 실행","最近","最近"}):tr({"Previous","이전 실행","上次","上次"});
            if(guided)title=j?tr({"Trial","시험 설정","试用","試用"}):tr({"Original","기존 설정","原设置","原設定"});
            textAt(0,title,239+j*183,63,19,j?gold:paper,177,2);
        }
        for (int i=0;i<(advice && !c.sensors?6:8);++i) {
            int y=100+44*i;
            box(0,22,y,596,41,9,i==2?0x473020:tile);
            textAt(0,c.sensors?moreLabels[i]:labels[i],36,y+9,17,i==2?gold:paper,203);
            for (int j=0;j<2;++j) {
                auto metric=c.sensors?moreKeys[i]:keys[i];
                long long n=advice?median(d,j,metric):number(d,string(j?"run.":"prev.")+metric);
                if(guided)n=j && plan.result==UNTRIED?-1:number(d,string(j?"try.":"run.")+metric);
                textAt(0,fmt(n,c.sensors?moreScales[i]:scales[i],c.sensors?moreUnits[i]:units[i]),239+j*183,y+8,18,j?gold:paper,177,2);
            }
        }
        if (advice && !c.sensors) {
            auto a=median(d,0,"held"), b=median(d,1,"held");
            string delta=tr({"Total held","멈춘 시간 합계","停顿总时长","停頓總時間"});
            delta+="   B − A     ";
            delta+=a<0 || b<0?"—":(b<a?"−":b>a?"+":"")+fmt(std::abs(b-a),1000," ms");
            if (a>0 && b>=0) delta+=string("  (")+(b<a?"−":b>a?"+":"")+fmt(std::abs(b-a)*1000/a,10,"%)");
            textAt(0,delta,20,382,20,gold,600,1);
            textAt(0,tr({"Goal: 30% less held time, stable speed, FPS and peak gap","목표  ·  멈춤 30% 감소, 속도와 FPS 유지, 최장 간격 악화 없음",
                         "目标：停顿减少 30%，速度、帧率及最长间隔不退化","目標：停頓減少 30%，速度、幀率及最長間隔不退化"}),20,429,16,muted,600,1);
        }
    }
    if (c.page==0) {
        int which=pending(d);
        if (which>=0) {
            line(78,string(which?"B":"A")+"   ·   180 s    /    "+tr({"Held","멈춤","停顿","停頓"})+"   "+fmt(number(d,"test.held"),1000," ms"),true);
            line(124,tr({"Same route, power mode and warm cache?","같은 구간과 전원 모드에서 캐시가 쌓인 뒤 측정했나요?",
                         "相同路线、电源模式且已预热缓存？","相同路線、電源模式且已預熱快取？"}));
            line(158,tr({"Check for missing effects, flicker and broken textures.","효과 누락, 깜빡임, 텍스처 깨짐도 확인하세요.",
                         "请确认特效、闪烁及纹理是否正常。","請確認特效、閃爍與紋理是否正常。"}));
            button(0,tr({"Same conditions, picture OK • Count test","같은 조건이고 화질 정상  ·  결과 포함","条件相同，画面正常 · 计入","條件相同，畫面正常 · 計入"}),status!=CHANGED);
            button(1,tr({"Visual issue • Block advice","화질 오류  ·  추천 보류","画面异常 · 暂停建议","畫面異常 · 暫停建議"}));
            button(2,tr({"Discard this test","이번 측정 제외","放弃此次测试","放棄此次測試"}));
        } else {
            string reason=c.get("run.rejected");
            line(81,reason=="log"?tr({"Shader report missing","셰이더 로그 누락으로 측정 제외","缺少着色器日志","缺少著色器記錄"}):
                reason=="quality"?tr({"Rendering issue • Test rejected","렌더링 오류로 측정 제외","画面异常，测试无效","畫面異常，測試無效"}):
                reason=="skip"?tr({"Skipped draws • Test rejected","그리기 누락으로 측정 제외","跳过绘制，测试无效","跳過繪製，測試無效"}):
                !reason.empty()?tr({"Test interrupted or invalid","측정 중단 또는 조건 변경","测试中断或无效","測試中斷或無效"}):
                tr({"Top screen • Menu time excluded","상단 화면 기준  ·  메뉴 시간 제외","上屏 · 不含菜单时间","上螢幕 · 不含選單時間"}),true);
            line(124,tr({"Shader waits can overlap holds. A dash means no data.","셰이더 대기는 멈춘 시간과 겹칠 수 있어요. — 는 미측정입니다.",
                         "着色器等待可能与停顿重叠。— 表示未测量。","著色器等待可能與停頓重疊。— 表示未測量。"}));
            line(158,tr({"Quit normally to record a session.","게임을 정상 종료하면 이번 기록이 저장됩니다.","正常退出游戏后保存记录。","正常退出遊戲後儲存記錄。"}));
            button(0,tr({"Compare settings","설정 비교 열기","对比设置","比較設定"}));
            line(295,tr({"Save A, adjust B, then launch each setting.","A를 저장하고 B를 조정한 뒤 각각 실행하세요.","保存 A，调整 B，分别启动。","儲存 A，調整 B，分別啟動。"}));
            line(331,tr({"Same scene • Pause with F, press L2, play 180 s.","같은 장면에서 F로 멈춘 뒤 L2를 누르고 180초간 플레이하세요.",
                         "同一场景按 F 暂停，按 L2 游玩 180 秒。","同一場景按 F 暫停，按 L2 遊玩 180 秒。"}));
        }
        hint=tr({"L / R   Switch tab","L / R   탭 이동","L / R   切换页面","L / R   切換頁面"});
    } else if (c.page==1) {
        string code=c.ready()?c.get(c.previewA?"A":"B"):current;
        if (pinned) {
            int fit=code[1]-'0',cut=fit==2?40:fit==3?12:0,h=fit==0?384:fit==4?400:fit==3?430:480;
            panel(0,cut,0,400-2*cut,0,(480-h)/2,640,h);
        } else textAt(0,tr({"F then Y in game to pin a scene","게임에서 F를 누른 뒤 Y로 장면을 기록하세요",
                            "游戏中按 F 再按 Y 记录画面","遊戲中按 F 再按 Y 記錄畫面"}),28,223,20,paper,584,1);
        box(0,18,14,252,39,10,tile);
        textAt(0,string(!c.ready()?"":c.previewA?"A   ":"B   ")+tr({"Fit preview","화면 맞춤 미리보기","显示预览","顯示預覽"}),24,21,17,gold,240,1);
        if (c.ready()) {
            const auto a=c.get("A"),b=c.get("B");
            box(1,20,66,203,37,10,c.row==0?gold:tile);
            textAt(1,tr({"New baseline","기준 다시 저장","重设基准","重設基準"}),20,73,16,c.row==0?ink:paper,203,1);
            textAt(1,tr({"A   Baseline","A   기준","A   基准","A   基準"}),224,73,16,muted,179,1);
            textAt(1,tr({"B   Edit","B   편집","B   编辑","B   編輯"}),404,73,16,gold,216,1);
            for (int i=0;i<compareCount;++i) {
                int y=compareTop+i*comparePitch;
                const auto& opt=peel::options[rows[i]];
                bool on=c.row==i+1, changed=a[i]!=b[i];
                box(1,20,y,600,comparePitch-2,9,on?gold:changed?0x34291f:tile);
                if (changed) box(1,29,y+10,5,13,2,on?ink:gold);
                textAt(1,opt.name.get(words.lang),42,y+5,16,on?ink:paper,180);
                textAt(1,opt.choices[a[i]-'0'].title.get(words.lang),224,y+5,16,on?ink:muted,179,1);
                auto col=on?ink:changed?gold:muted;
                textAt(1,"‹",406,y+1,20,col,20,1);
                textAt(1,opt.choices[b[i]-'0'].title.get(words.lang),427,y+5,16,col,166,1);
                textAt(1,"›",594,y+1,20,col,20,1);
            }
            for (int i=0;i<2;++i) {
                int x=20+305*i;
                bool on=c.row==compareActions+i;
                box(1,x,325,295,49,12,on?gold:tile);
                textAt(1,i?tr({"Use B","B 적용","应用 B","套用 B"}):tr({"Restore A","A 복원","恢复 A","還原 A"}),x,336,18,on?ink:paper,295,1);
            }
        } else {
            button(0,tr({"Save current settings as A","현재 설정을 기준 A로 저장","将当前设置保存为 A","將目前設定儲存為 A"}));
            line(162,tr({"A keeps your original settings. Edit B with Left / Right.","A는 그대로 두고 좌우 버튼으로 B를 바꿉니다.","保存 A，左右调整 B。","保留 A，左右調整 B。"}));
            line(211,tr({"Y previews fit on the pinned picture.","Y로 기록한 장면의 화면 맞춤을 비교하세요.","按 Y 预览显示比例。","按 Y 預覽顯示比例。"}));
            line(260,tr({"Check image quality in game after launch.","화질 변화는 게임을 다시 실행해 확인하세요.","重启游戏检查画质。","重啟遊戲檢查畫質。"}));
        }
        hint=pending(d)>=0?tr({"Review the test on History first","실행 기록에서 측정 결과를 먼저 확인하세요","请先确认测试结果","請先確認測試結果"}):
            tr({"Next launch • Active","다음 실행 시 적용  ·  현재 설정","下次启动 · 当前","下次啟動 · 目前"})+string(active<0?"  —":active?"  B":"  A");
    } else if(guided) {
        const peel::Text causes[]={
            {"Play at fixed resolution for at least 60 s","고정 배율로 60초 이상 플레이하세요","请用固定倍率游玩至少 60 秒","請用固定倍率遊玩至少 60 秒"},
            {"Need a fresh session with matching settings","현재 설정으로 다시 측정해 주세요","请用当前设置重新测量","請用目前設定重新測量"},
            {"Shader waits stand out","셰이더 대기가 두드러져요","着色器等待较多","著色器等待較多"},
            {"Long GPU waits at reduced speed","게임 속도가 낮고 GPU 대기가 길어요","速度较低，GPU 等待较长","速度較低，GPU 等待較長"},
            {"Main CPU thread is busy","CPU 주 스레드 부하가 높아요","CPU 主线程繁忙","CPU 主執行緒繁忙"},
            {"Stable speed · Try more detail","속도 안정 · 한 단계 높은 해상도 시험 가능","速度稳定，可试用更高倍率","速度穩定，可試用更高倍率"},
            {"Keep your current settings","현재 설정 유지를 권장해요","建议保持当前设置","建議保持目前設定"},
            {"No clear bottleneck detected","병목을 특정하기 어려워요","瓶颈不明确","瓶頸不明確"},
            {"Advice paused after repeated failures","반복된 실행 오류로 추천 보류","多次异常，暂停建议","多次異常，暫停建議"}};
        bool better=plan.result==IMPROVED,done=plan.result!=UNTRIED;
        bool applied=adviceUndoRow(m.prefs)>=0 && c.get("try.code")==guideCode(m.prefs);
        line(78,applied?tr({"Change saved for this game","이 게임에 추천 설정을 저장했어요","设置已保存","設定已儲存"}):
            d.count("defect")?tr({"Visual issue · Advice paused","화질 오류로 추천 보류","画面异常，暂停建议","畫面異常，暫停建議"}):
            better?tr({"Trial looks promising · Original settings restored","시험 결과 양호 · 현재는 기존 설정","试用效果良好，已恢复原设置","試用效果良好，已還原原設定"}):
            plan.result==NO_GAIN?tr({"No clear gain · Original settings kept","개선 효과 부족 · 기존 설정 유지","改善不明显，保留原设置","改善不明顯，保留原設定"}):
            done?tr({"Trial inconclusive · Original settings kept","비교 조건 미충족 · 기존 설정 유지","无法对比，保留原设置","無法比較，保留原設定"}):
            plan.why==STEADY && m.prefs.diagnostics() && checkAudio(d,"run.")?
                tr({"Check audio before changing settings","설정 변경 전 오디오를 다시 확인하세요","更改设置前请确认音频","變更設定前請確認音訊"}):
            tr(causes[plan.why]),true);
        line(120,applied?tr({"Use Undo to restore only this setting.","적용 취소로 이 항목만 원래대로 복원할 수 있어요.","撤销可单独还原此项。","復原可單獨還原此項。"}):
            better?tr({"Save only if the scene matched and graphics looked right.","같은 구간에서 화면이 정상일 때만 저장하세요.","仅在场景相同且画面正常时保存。","僅在場景相同且畫面正常時儲存。"}):
            plan.available()?tr({"Play the same route for a similar duration, then Quit.","같은 구간을 비슷한 시간 동안 플레이하고 종료하세요.","请在相同路线游玩相近时长后退出。","請在相同路線遊玩相近時長後退出。"}):
            plan.why==UNSTABLE?tr({"Play once and quit normally to resume.","한 번 정상적으로 플레이하고 종료하면 재개합니다.","正常游玩并退出一次即可恢复。","正常遊玩並退出一次即可恢復。"}):
            plan.why==SHADERS?tr({"Repeat this route with the cache warmed up.","캐시가 쌓인 뒤 같은 구간을 다시 플레이하세요.","缓存预热后再试相同路线。","快取預熱後再試相同路線。"}):
            plan.why==THREAD?tr({"Lower resolution may not improve CPU time.","해상도를 낮춰도 CPU 부하는 비슷할 수 있어요.","降低倍率可能无法改善 CPU 瓶颈。","降低倍率可能無法改善 CPU 瓶頸。"}):
            tr({"Use normal speed, no state load, then quit from F.","일반 속도로 상태 불러오기 없이 플레이 후 F로 종료하세요.","正常速度游玩，不读即时存档，按 F 退出。","正常速度遊玩，不讀即時存檔，按 F 退出。"}));
        line(158,plan.available() && !better?tr({"One launch · Quick Resume off · Save in game","임시 실행 · 빠른 이어하기 끔 · 게임 내 저장 권장","仅运行一次，关闭快速继续和自动保存","僅執行一次，關閉快速繼續和自動儲存"}):
            tr({"Y for details · Compare for a controlled A/B test","Y 상세 수치 · 설정 비교에서 A/B 정밀 측정","Y 查看详情，对比页可做 A/B 测试","Y 查看詳情，對比頁可做 A/B 測試"}));
        button(0,better?tr({"Save tested setting","시험한 설정 저장","保存试用设置","儲存試用設定"}):
            plan.available()?tr({"Try once","한 번만 시험 실행","试用一次","試用一次"}):
            tr({"Compare settings","설정 비교 열기","对比设置","比較設定"}));
        button(1,tr({"Undo last application","마지막 적용 취소","撤销上次应用","復原上次套用"}),c.canUndo(m.prefs));
        button(2,tr({"Report a visual issue","화질 오류 표시","标记画面异常","標記畫面異常"}));
    } else if (c.page==2) {
        const peel::Text reasons[]={
            {"Save two different settings","서로 다른 A와 B가 필요합니다","请保存不同的 A 和 B","請儲存不同的 A 和 B"},
            {"Build or settings changed • Start a new A","빌드 또는 조건 변경  ·  A를 새로 저장하세요","环境变化，请重设 A","環境變更，請重設 A"},
            {"Visual issue • Advice blocked","화질 오류로 추천 보류","画面异常，暂停建议","畫面異常，暫停建議"},
            {"Review the latest test first","실행 기록에서 측정 결과를 확인하세요","请确认测试结果","請確認測試結果"},
            {"Need three clean tests per setting","A와 B 각각 정상 측정 3회가 필요합니다","A 和 B 各需三次有效测试","A 和 B 各需三次有效測試"},
            {"Held time did not fall by 30%","멈춘 시간이 30% 이상 줄지 않았습니다","停顿降幅不足 30%","停頓降幅不足 30%"},
            {"Speed, FPS or peak gap regressed","속도, FPS 또는 최장 표시 간격 악화","速度、帧率或最长间隔退化","速度、幀率或最長間隔退化"},
            {"B recommended • Shorter holds","B 추천  ·  멈춘 시간 감소","建议 B · 停顿更短","建議 B · 停頓更短"},
            {"Missing bottom display samples","하단 화면 측정값 부족","缺少下屏数据","缺少下螢幕資料"},
            {"Bottom display regressed","하단 FPS 또는 멈춤 악화","下屏表现退化","下螢幕表現退化"},
            {"Half-scale effect not verified","렌더 타깃 축소 효과 미확인","未确认目标缩小效果","未確認目標縮小效果"}};
        line(78,automatic?tr({"Switch to Fixed for A/B tests","고정 배율에서 A/B 측정 가능","请使用固定模式测试","請使用固定模式測試"}):tr(reasons[status]),true);
        if (status==RECOMMEND && !automatic) {
            string changes;
            const auto b=c.get("B");
            for (int i=0;i<compareCount;++i) if (current[i]!=b[i]) {
                if (!changes.empty()) changes+="    ·    ";
                changes+=peel::options[rows[i]].choices[b[i]-'0'].title.get(words.lang);
            }
            line(121,changes.empty()?tr({"Already using B","현재 B 설정을 사용하고 있습니다","已使用 B","已使用 B"}):changes);
            line(158,tr({"Review the differences in Compare.","설정 비교에서 변경 항목을 확인할 수 있습니다.","在对比页查看差异。","在比較頁查看差異。"}));
        } else {
            line(121,tr({"Same route, warm cache • F then L2 for 180 s","같은 구간 반복  ·  캐시 준비 후 F → L2로 180초 측정","同一路线，缓存预热，F → L2 测 180 秒","同一路線，快取預熱，F → L2 測 180 秒"}));
            line(158,tr({"Count three clean tests per setting.","화면 오류 없는 결과를 각 설정에서 3회씩 기록하세요.","两组各需三次正常测试。","兩組各需三次正常測試。"}));
        }
        button(0,automatic?tr({"Open Auto scale","자동 배율 열기","打开动态分辨率","開啟動態解析度"}):
            status==REVIEW?tr({"Review test","측정 결과 확인","确认测试","確認測試"}):
            status!=RECOMMEND?tr({"Compare settings","설정 비교 열기","对比设置","比較設定"}):
            active==1?tr({"B in use","B 사용 중","正在使用 B","正在使用 B"}):tr({"Apply recommended B","추천 B 적용","应用建议 B","套用建議 B"}),
            automatic || status!=RECOMMEND || active!=1);
        button(1,tr({"Undo last application","마지막 적용 취소","撤销上次应用","復原上次套用"}),c.canUndo(m.prefs));
        button(2,tr({"Report a visual issue","화질 오류 표시","标记画面异常","標記畫面異常"}));
        hint=tr({"This game only • Next launch","이 게임에만 다음 실행부터 적용","仅本游戏 · 下次启动","僅此遊戲 · 下次啟動"});
    }
    if(c.page==2 && !automatic && pending(d)<0)
        hint=guided?tr({"X   A/B results","X   A/B 측정 결과","X   A/B 结果","X   A/B 結果"}):
            tr({"X   Session advice","X   플레이 기록으로 추천","X   游玩建议","X   遊玩建議"});
    if(guided && c.confirm && !c.row && plan.result!=IMPROVED)
        hint=tr({"A to start a single trial  ·  B to cancel","A 시험 실행  ·  B 취소","A 开始试用 · B 取消","A 開始試用 · B 取消"});
    else if (c.confirm && (c.page==3 || (c.page==1 && c.row>=7) || (c.page==2 && c.row<2)))
        hint=tr({"A to apply next launch  •  B to cancel","A 확인 시 다음 실행부터 적용  ·  B 취소","按 A 确认，下次启动生效 · B 取消","按 A 確認，下次啟動生效 · B 取消"});
    else if (c.confirm) hint=c.page==1 && c.row<=6?
        tr({"A again to reset test results • B to cancel","A 다시 누르면 측정 결과 초기화  ·  B 취소","再次按 A 重置测试 · B 取消","再次按 A 重設測試 · B 取消"}):
        tr({"A again to confirm • B to cancel","A 다시 눌러 확인  ·  B 취소","再次按 A 确认 · B 取消","再次按 A 確認 · B 取消"});
    else if (c.error && c.page==3 && !scaleReady(m.prefs))
        hint=tr({"1× required • Settings unchanged","내부 해상도 1배 필요  ·  변경 없음","需要 1× · 未更改","需要 1× · 未更改"});
    else if (c.error) hint=tr({"Unavailable • Check settings and test status","처리 실패  ·  설정과 측정 상태를 확인하세요","操作失败，请检查设置","操作失敗，請檢查設定"});
    else if (c.saved && !(c.page==1 && c.row<=6)) hint=tr({"Saved","저장 완료","已保存","已儲存"});
    if (c.saved && !c.error && !c.confirm) {
        mark(1,32,385,20,MARK_CHECK,mint);
        if (c.page==1 && c.row<=6) hint=tr({"Comparison saved • Game settings unchanged",
            "비교 저장 완료  ·  게임 설정은 그대로입니다","已保存对比 · 游戏设置未变","已儲存比較 · 遊戲設定未變"});
    }
    if(c.details && !c.confirm && !c.error && !c.saved) {
        if(m.prefs.diagnostics()) {
            hint=c.diagnosis?tr({"3 / 3    ← →   Auto diagnosis · Baseline","3 / 3    ← →   자동 진단 · 기준 실행","3 / 3    ← →   自动诊断 · 基准运行","3 / 3    ← →   自動診斷 · 基準執行"}):
                c.sensors?tr({"2 / 3    ← →   Panels & sensors","2 / 3    ← →   두 화면과 센서","2 / 3    ← →   双屏与传感器","2 / 3    ← →   雙螢幕與感測器"}):
                    tr({"1 / 3    ← →   Metrics · Sensors · Diagnosis","1 / 3    ← →   수치 · 센서 · 자동 진단","1 / 3    ← →   数据 · 传感器 · 诊断","1 / 3    ← →   資料 · 感測器 · 診斷"});
        } else hint=c.sensors?tr({"2 / 2   Input to next flip (est.)   ·   — unavailable","2 / 2   입력 감지부터 다음 표시까지 추정   ·   — 미측정","2 / 2   输入至下帧估计值   ·   — 无数据","2 / 2   輸入至下幀估計值   ·   — 無資料"}):
            tr({"1 / 2    ← →   Both screens & temperatures","1 / 2    ← →   두 화면과 온도","1 / 2    ← →   双屏与温度","1 / 2    ← →   雙螢幕與溫度"});
        textAt(1,"‹",20,376,27,gold,47,1);
        textAt(1,"›",571,376,27,gold,47,1);
    }
    if(c.page==2 && !c.confirm && !c.details && !c.error && !c.saved) {
        textAt(1,hint,24,385,15,muted,302,1);
        cardButton(340,370,278,46,"START",tr({"Performance data","성능 학습 기록","性能记录","效能紀錄"}));
    } else textAt(1,hint,56,385,16,c.confirm || c.error?gold:c.saved?mint:muted,528,1);
    cardButton(20,424,166,46,"B",c.confirm?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
    if (c.page==1 && c.ready() && !c.confirm)
        cardButton(195,424,220,46,"Y",tr({"Preview A/B","A/B 미리보기","预览 A/B","預覽 A/B"}));
    if ((c.page==0 || c.page==2) && !c.confirm)
        cardButton(195,424,220,46,"Y",c.details?tr({"Summary","요약","摘要","摘要"}):tr({"Details","상세 수치","详细数据","詳細數據"}));
    cardButton(425,424,195,46,"A",c.confirm?tr({"Confirm","확인","确认","確認"}):
        c.page==1 && c.row>0 && c.row<=6?tr({"Change","변경","更改","變更"}):tr({"Select","선택","选择","選擇"}),c.confirm);
}
