// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "lab.h"

namespace peel::lab {
// Ordinary sessions supply a hypothesis. Only a one-launch trial can offer Save.
// Preserve the separate 3 x 180 s manual comparison and its six-field file format.
enum Signal { COLLECT, EXCLUDED, SHADERS, RENDER, THREAD, HEADROOM, STEADY, UNCLEAR, UNSTABLE };
enum Result { UNTRIED, INVALID_TRIAL, NO_GAIN, IMPROVED };
struct Advice {
    Signal why=COLLECT;
    Result result=UNTRIED;
    int row=-1, from=0, to=0;
    string target;
    bool available() const {return row>=0;}
    string change() const {
        if(!available())return {};
        const auto& o=options[row];
        return o.key+"="+o.choices[to].value;
    }
};
inline string guideCode(const Preferences& p) {return snapshot(p)+char('0'+p.index(3,true));}
inline long long perMinute(const Values& d,string prefix,string metric) {
    auto t=number(d,prefix+"time"),v=number(d,prefix+metric);
    return t>0 && v>=0 && v<=t ? (v*60000+t/2)/t : -1; // ms/min
}
inline bool usable(const Values& d,string prefix,const string& ctx,const string& code) {
    auto n=[&](const char* key){return number(d,prefix+key);};
    auto t=n("time");
    return !ctx.empty() && field(d,prefix+"context")==ctx && field(d,prefix+"code")==code &&
        n("clean")==1 && t>=60000000 && t<=86400000000LL && n("quality")==0 &&
        n("speed")>0 && n("speed")<=1050 && n("fps")>0 && n("fps")<=2400 &&
        n("worst")>0 && n("worst")<=t && n("bottom")>0 && n("bottom")<=2400 &&
        n("bottomtime")>=t*9/10 && n("bottomtime")<=t*11/10 &&
        n("samples")>=t/2000000 && n("thread")>=0 && n("thread")<=1000 &&
        n("wait")>=0 && n("wait")<=t*4 && n("shader")>=0 && n("shader")<=t*4 &&
        perMinute(d,prefix,"held")>=0 && perMinute(d,prefix,"bottomheld")>=0;
}
// A recovery can occur at startup. Repeated recoveries or a full hold's
// worth of lost audio are reasons to retest, not proof of A/V drift.
inline bool checkAudio(const Values& d,const string& prefix) {
    return number(d,prefix+"recoveries")>=2 || number(d,prefix+"dropped_ms")>=100;
}
inline Advice advise(const Values& d,const string& ctx,const Preferences& p) {
    Advice a;
    auto n=[&](string key){return number(d,"run."+key);};
    if(failures(p)>=2){a.why=UNSTABLE;return a;}
    auto code=guideCode(p);
    if(scaleMode(p) || d.count("defect") || pending(d)>=0 ||
       !usable(d,"run.",ctx,code)) {
        if(n("time")>=60000000)a.why=EXCLUDED;
        return a;
    }
    auto duration=n("time"),busy=n("thread"),wait=n("wait"),shader=n("shader");
    auto change=[&](int index,int pos,int value){
        a.row=index;a.from=code[pos]-'0';a.to=value;a.target=code;
        a.target[pos]=char('0'+value);
    };
    int res=code[0]-'0';
    if(shader*100>=duration) a.why=SHADERS;
    else if(n("speed")<970) {
        if(wait*10>=duration && wait>shader*2) {
            a.why=RENDER;
            if(res>0)change(0,0,res-1);
            else if(code[2]!='0')change(2,2,0);
        } else if(busy>=900 && wait*20<duration && shader*100<duration) {
            a.why=THREAD;
            if(code.back()=='0')change(3,6,1);
        } else a.why=UNCLEAR;
    } else if(n("speed")>=995 && !(p.diagnostics() && checkAudio(d,"run.")) && !n("held") && !n("bottomheld") &&
              busy<800 && wait*20<duration && shader*200<duration &&
              res+1<int(options[0].choices.size())) {
        a.why=HEADROOM;
        change(0,0,res+1);
    } else a.why=STEADY;
    if(!a.available() || !d.count("try.code"))return a;
    a.result=INVALID_TRIAL;
    if(!usable(d,"try.",ctx,a.target))return a;
    auto b=[&](string key){return number(d,"try."+key);};
    // A cold shader pass can dominate one short session.
    if(b("time")*5<duration*4 || b("time")*5>duration*6 || b("shader")*100>=b("time"))return a;
    a.result=NO_GAIN;
    if(p.diagnostics() && checkAudio(d,"try.") && !checkAudio(d,"run.") &&
       n("recoveries")>=0 && n("dropped_ms")>=0)return a;
    auto holds=perMinute(d,"run.","held"),after=perMinute(d,"try.","held");
    if(b("bottom")+2<n("bottom") || b("fps")+2<n("fps") ||
       perMinute(d,"try.","bottomheld")>perMinute(d,"run.","bottomheld") ||
       b("worst")>n("worst")+2000 || after>holds || b("speed")+5<n("speed"))return a;
    if(a.why==HEADROOM ? b("speed")>=990 :
       (b("speed")>=n("speed")+20 || (holds>=100 && after*10<=holds*7)))a.result=IMPROVED;
    return a;
}
// This view describes the last baseline for this game, never another
// title's last.log or an unconfirmed trial. Advice still owns the actions.
enum class Finding { Missing, Failed, Changed, Partial, Slow, Holds, Audio, Both, Stable, Limited };
// Both surfaces classify the same measurements. A trial is exported as the
// last run, while the game card deliberately keeps showing its baseline.
inline Finding playbackFinding(const Values& d,const string& prefix,const string& ctx,
                               const string& code,bool audioEnabled) {
    auto n=[&](string k){return number(d,prefix+k);};
    if(n("time")<=0)return Finding::Missing;
    if(n("clean")!=1 || n("time")<60000000 || n("time")>86400000000LL ||
       n("speed")<=0 || n("speed")>1050 || n("count")<0 || d.count("defect"))
        return Finding::Partial;
    bool audio=audioEnabled && checkAudio(d,prefix);
    if(audio && n("count")>0)return Finding::Both;
    if(n("speed")<970)return Finding::Slow;
    if(audio)return Finding::Audio;
    if(n("count")>0)return Finding::Holds;
    if(n("recoveries")<0 || n("dropped_ms")<0 || n("stretched_ms")<0 ||
       !usable(d,prefix,ctx,code))return Finding::Limited;
    return Finding::Stable;
}
inline const char* findingCode(Finding f) {
    switch(f) {
    case Finding::Both:return "both";
    case Finding::Audio:return "audio";
    case Finding::Holds:return "gaps";
    case Finding::Slow:return "slow";
    case Finding::Partial:return "partial";
    case Finding::Stable:return "clean";
    default:return "limited";
    }
}
inline Finding diagnose(const Values& d,const string& ctx,const Preferences& p,const Advice& plan) {
    if(plan.why==UNSTABLE || (!plan.available() && failures(p)>0))return Finding::Failed;
    if(number(d,"run.time")<=0)return Finding::Missing;
    if(ctx.empty() || field(d,"run.context")!=ctx || field(d,"run.code")!=guideCode(p) ||
       max(0LL,number(d,"run.auto"))!=scaleMode(p))return Finding::Changed;
    return playbackFinding(d,"run.",ctx,guideCode(p),p.diagnostics());
}
// An undo record owns one option only. Never replace later user changes.
inline int adviceUndoRow(const Preferences& p) {
    const auto& d=p.game;
    for(int i:{0,2,3}) {
        const auto& o=options[i];
        if(field(d,"advice.key")!=o.key || !p.game.count(o.key) ||
           p.game.at(o.key)!=field(d,"advice.applied"))continue;
        auto old=field(d,"advice.old");
        if(old=="-" || any_of(o.choices.begin(),o.choices.end(),[&](auto& c){return c.value==old;}))return i;
    }
    return -1;
}
// Both menus report the same baseline and trial outcome.
inline const char *adviceHeadline(const Values& d,const Preferences& p,const Advice& plan,Language lang) {
    auto tr=[&](Text text){return text.get(lang);};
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
    bool applied=adviceUndoRow(p)>=0 && field(d,"try.code")==guideCode(p);
    return applied?tr({"Change saved for this game","이 게임에 추천 설정을 저장했어요","设置已保存","設定已儲存"}):
        d.count("defect")?tr({"Visual issue · Advice paused","화질 오류로 추천 보류","画面异常，暂停建议","畫面異常，暫停建議"}):
        better?tr({"Trial looks promising · Original settings restored","시험 결과 양호 · 현재는 기존 설정","试用效果良好，已恢复原设置","試用效果良好，已還原原設定"}):
        plan.result==NO_GAIN?tr({"No clear gain · Original settings kept","개선 효과 부족 · 기존 설정 유지","改善不明显，保留原设置","改善不明顯，保留原設定"}):
        done?tr({"Trial inconclusive · Original settings kept","비교 조건 미충족 · 기존 설정 유지","无法对比，保留原设置","無法比較，保留原設定"}):
        plan.why==STEADY && p.diagnostics() && checkAudio(d,"run.")?
            tr({"Check audio before changing settings","설정 변경 전 오디오를 다시 확인하세요","更改设置前请确认音频","變更設定前請確認音訊"}):
        tr(causes[plan.why]);
}
}
