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
    } else if(n("speed")>=995 && !n("held") && !n("bottomheld") &&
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
    auto holds=perMinute(d,"run.","held"),after=perMinute(d,"try.","held");
    if(b("bottom")+2<n("bottom") || b("fps")+2<n("fps") ||
       perMinute(d,"try.","bottomheld")>perMinute(d,"run.","bottomheld") ||
       b("worst")>n("worst")+2000 || after>holds || b("speed")+5<n("speed"))return a;
    if(a.why==HEADROOM ? b("speed")>=990 :
       (b("speed")>=n("speed")+20 || (holds>=100 && after*10<=holds*7)))a.result=IMPROVED;
    return a;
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
}
