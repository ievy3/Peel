// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "learning.h"
namespace peel::learning {
struct Panel {
    bool open=false,confirm=false,blocked=false,unstable=false;
    int row=0,selected=0,notice=0;
    uint64_t id=0,platform=0;
    size_t stored=0;
    Stats stats;
    fs::path file;
    string current;
    int best=-1;
    const Record* comparison() const {
        if(blocked || selected<0 || selected>=int(stats.records.size()))return nullptr;
        const auto& r=stats.records[selected];
        if(!r.confidence() || r.code()==current)return nullptr;
        for(const auto& ref:stats.records)
            if(ref.code()==current && ref.confidence() && ref.ctx==r.ctx && ref.game==r.game)return &ref;
        return nullptr;
    }
    void load(const Preferences& p) {
        auto fresh=p;
        fresh.prepare(file);
        current=lab::guideCode(fresh);
        platform=file.empty()?0:identity(lab::context(fresh,file,true));
        id=file.empty()?0:gameId(p.path);
        stats=Database().readStats(id);
        stored=stats.records.size();
        auto& records=stats.records;
        records.erase(remove_if(records.begin(),records.end(),[&](const Record& r){
            return !r.matches(current,platform);
        }),records.end());
        sort(records.begin(),records.end(),[](auto& a,auto& b){
            if(bool(a.confidence())!=bool(b.confidence()))return bool(a.confidence());
            return a.score()!=b.score()?a.score()>b.score():a.sequence>b.sequence;
        });
        auto data=id?read(lab::file(p.path)):Values{};
        unstable=lab::failures(p)>=2;
        blocked=unstable || !stats.ok || !id || !platform || lab::scaleMode(p) || data.count("defect") ||
                lab::pending(data)>=0 || p.game.count("compat015.active");
        best=-1;selected=0;
        if(blocked)return;
        const Record* baseline=nullptr;
        for(const auto& r:records)if(r.code()==current)baseline=&r;
        for(size_t i=0;i<records.size();++i) {
            const auto& r=records[i];
            if(r.code()==current || !r.confidence())continue;
            if(baseline?r.beats(*baseline):r.mean[Record::Speed]>=970) {
                best=selected=int(i);break;
            }
        }
    }
    void start(const Preferences& p,const fs::path& rom) {
        *this=Panel{};open=true;file=rom;
        try{load(p);}catch(...){stats.ok=false;blocked=true;notice=-1;}
    }
    bool enabled(const Preferences& p) const {
        if(row==3)return stats.ok && stats.bytes;
        if(!id || !stats.ok)return false;
        if(row==2)return stored;
        if(row==1)return canUndo(p);
        return !blocked && best==selected;
    }
    void key(Preferences& p,banana::Key k) {
        using banana::Key;
        notice=0;
        if(k==Key::B || k==Key::MENU) {
            if(confirm)confirm=false;else open=false;
            return;
        }
        if(!confirm) {
            if(k==Key::UP || k==Key::DOWN)row=(row+(k==Key::UP?3:1))%4;
            if((k==Key::LEFT || k==Key::RIGHT) && !stats.records.empty()) {
                int n=int(stats.records.size());
                selected=(selected+n+(k==Key::LEFT?-1:1))%n;
            }
            if(k==Key::A && enabled(p))confirm=true;
            return;
        }
        if(k!=(row>=2?Key::X:Key::A))return;
        confirm=false;
        try {
            bool ok=false;
            if(row>=2)ok=Database(true).reset(id,row==3);
            else if(row==1)ok=undo(p);
            else if(best>=0 && best==selected) {
                const auto expected=stats.records[best].checksum;
                Preferences fresh;fresh.path=p.path;fresh.game=read(p.path);fresh.prepare(file);
                const auto previous=current;
                load(fresh);
                if(previous==current && p.game==fresh.game && best>=0 &&
                   stats.records[best].checksum==expected)ok=apply(p,stats.records[best],platform);
            }
            load(p);
            notice=ok?1:-1;
        } catch(...) {notice=-1;blocked=true;best=-1;}
    }
    void tap(Preferences& p,int x,int y) {
        using banana::Key;
        if(x<22 || x>=618)return;
        if(y>=404 && y<464)key(p,x<221?Key::B:confirm && row>=2?Key::X:Key::A);
        else if(!confirm && y>=62 && y<114)key(p,x<320?Key::LEFT:Key::RIGHT);
        else if(!confirm && y>=125 && y<345) {
            int i=(y-125)/55;
            if(i==row)key(p,Key::A);
            else {row=i;notice=0;}
        }
    }
};
}
