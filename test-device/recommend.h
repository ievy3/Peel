// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "share-card.h"

// Settings combos shared on the Peel 3DS Settings site. manage.py downloads
// and filters them. Applying one rewrites only this game's profile, after a
// backup that a single undo restores.
namespace peel::recommend {
using namespace std;
struct Combo {
    int measured=0, cards=0, speed=-1, pause=-1;   // speed in tenths of a percent, pause in ms
    vector<pair<string,string>> values;
};

inline const Text scaleName{"Auto scale","자동 배율","自动倍率","自動倍率"};
inline const Choice scaleChoices[]={off,{"bottom",{"Bottom only","하단만","仅下屏","僅下螢幕"}},
                                    {"dual",{"Both screens","두 화면","双屏","雙螢幕"}}};

// Row in options[] for a key this game's profile can hold, or -1.
inline int row(const string& key) {
    for (int i=0;i<int(options.size());++i) {
        if (options[i].key!=key) continue;
        bool shared=i>=graphicsRow && !gameGraphics(i);
        return shared || globalOnly(i) || i==modRow || !share::shareable(key) ? -1 : i;
    }
    return -1;
}
inline const Choice* choice(const string& key,const string& value) {
    if (key=="peel_dynamic_scale") {
        for (auto& c:scaleChoices) if (c.value==value) return &c;
        return nullptr;
    }
    int i=row(key);
    if (i<0) return nullptr;
    for (auto& c:options[i].choices) if (c.value==value) return &c;
    return nullptr;
}
inline string label(const string& key,const string& value,Language lang) {
    auto c=choice(key,value);
    if (!c) return key+" "+value;
    const char* name=key=="peel_dynamic_scale"?scaleName.get(lang):options[row(key)].name.get(lang);
    return string(name)+"  "+c->title.get(lang);
}
inline string summary(const Combo& c,Language lang) {
    if (c.values.empty()) return Text{"Peel defaults","Peel 기본값","Peel 默认值","Peel 預設值"}.get(lang);
    string out;
    for (auto& kv:c.values) out+=(out.empty()?"":"  ·  ")+label(kv.first,kv.second,lang);
    return out;
}

// Keys a recommendation replaces. Personal ones (stick, theme, fast-forward)
// stay as the player set them, like the settings card leaves them out.
inline bool owned(const string& key) {
    return key=="peel_dynamic_scale" || key.rfind("compat015.",0)==0 || row(key)>=0;
}
inline fs::path backup(const fs::path& profile) { return profile.string()+".before-share"; }
inline bool undoable(const Preferences& p) {
    error_code ec;
    return !p.path.empty() && fs::is_regular_file(backup(p.path),ec);
}

// Lines after "recommend <n>": "combo <measured> <cards> <speed> <pause> <count>"
// then <count> lines of key=value. A combo Peel cannot apply exactly is dropped.
inline bool parse(istream& in,vector<Combo>& out) {
    out.clear();
    int n;
    if (!(in>>n) || n<0 || n>3) return false;
    for (int i=0;i<n;++i) {
        string word; Combo c; int count;
        if (!(in>>word>>c.measured>>c.cards>>c.speed>>c.pause>>count) || word!="combo" ||
            c.measured<0 || c.cards<0 || c.speed<-1 || c.pause<-1 || count<0 || count>24) return false;
        bool fits=true;
        for (int j=0;j<count;++j) {
            string line;
            if (!(in>>ws) || !getline(in,line)) return false;
            auto eq=line.find('=');
            if (eq==string::npos) return false;
            auto key=line.substr(0,eq), value=line.substr(eq+1);
            if (!choice(key,value)) fits=false;
            else c.values.emplace_back(key,value);
        }
        if (fits) out.push_back(std::move(c));
    }
    return true;
}

inline bool apply(Preferences& p,const Combo& c) {
    if (p.path.empty() || read(p.path)!=p.game || !save(backup(p.path),p.game)) return false;
    auto game=p.game;
    for (auto it=game.begin();it!=game.end();) it=owned(it->first)?game.erase(it):std::next(it);
    for (auto& kv:c.values) game[kv.first]=kv.second;
    if (!save(p.path,game)) return false;
    p.game=std::move(game);
    return true;
}
inline bool undo(Preferences& p) {
    if (!undoable(p) || read(p.path)!=p.game) return false;
    auto before=read(backup(p.path));
    if (!save(p.path,before)) return false;
    error_code ec;
    fs::remove(backup(p.path),ec);
    p.game=std::move(before);
    return true;
}
}
