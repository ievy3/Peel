// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "lab.h"

namespace peel::lab {
struct Controls {
    bool details=false, open=false, previewA=false, error=false, confirm=false, saved=false;
    int page=0, row=0, revision=0, editStep=1;
    Values data;
    string ctx;
    void start(Preferences& p,const fs::path& rom) {
        *this=Controls{};
        open=true;
        try {
            p.prepare(rom);
            ctx=context(p,rom);
            data=read(file(p.path));
        } catch (...) { error=true; }
    }
    string get(string k) const { return field(data,k); }
    bool ready() const { return valid(get("A")) && valid(get("B")); }
    int length() const { return page==1?(ready()?8:1):page==0 && pending(data)<0?1:3; }
    void go(int tab,const Preferences& p) {
        details=false;
        page=tab;
        row=tab==3?scaleMode(p):0;
        confirm=saved=error=false;
    }
    bool store(Preferences& p,Values next) {
        auto path=file(p.path);
        if (read(path)!=data || !save(path,next)) { error=true; return false; }
        data.swap(next);
        saved=true;
        return true;
    }
    bool canUndo(const Preferences& p) const {
        return valid(get("undo"),true) && get("applied")==snapshot(p,true);
    }
    // Persist the recovery point first. A failed profile write cannot apply half a preset.
    void apply(Preferences& p,string target,bool undo=false) {
        if (!valid(target,true)) { error=true; return; }
        if (read(p.path)!=p.game) { error=true; return; }
        if (!undo && target!=snapshot(p,true)) {
            auto d=data;
            d["undo"]=snapshot(p,true);
            d["applied"]=target;
            if (!store(p,d)) return;
        }
        if (!setProfile(p,target)) { error=true; return; }
        saved=true;
        if (undo) {
            auto d=data;
            d.erase("undo"); d.erase("applied");
            store(p,d);
        }
    }
    void act(Preferences& p,int step) {
        auto d=data;
        if (page==3) {
            if (row && !scaleReady(p)) { error=true; return; }
            if (row==scaleMode(p)) return;
            if (!confirm) { confirm=true; return; }
            confirm=false;
            saved=setScale(p,row);
            error=!saved;
            return;
        }
        if (page==0) {
            int which=pending(d);
            if (which<0) { go(1,p); return; }
            if (row!=2 && !confirm) { confirm=true; return; }
            confirm=false;
            if (row==0 && ctx==get("context") && !ctx.empty()) {
                int i=countRuns(d,which);
                if (i==3) {
                    for (int j=0;j<2;++j)
                        for (auto k:{"time","held","worst","count","fps","speed"})
                            d[sample(which,j)+k]=d[sample(which,j+1)+k];
                    i=2;
                }
                for (auto k:{"time","held","worst","count","fps","speed"})
                    d[sample(which,i)+k]=get(string("test.")+k);
            } else if (row==1) d["defect"]="1";
            else if (row==0) { error=true; return; }
            eraseGroup(d,"test.");
            if (store(p,d)) row=0;
            return;
        }
        if (page==1 && row==0) {
            if (ready() && !confirm) { confirm=true; return; }
            confirm=false;
            for (auto prefix:{"test.","a.","b."}) eraseGroup(d,prefix);
            d.erase("defect");
            d["context"]=ctx;
            d["A"]=d["B"]=snapshot(p);
            d["raw"]=snapshot(p,true);
            if (store(p,d)) { row=1; previewA=false; }
            return;
        }
        if (page==1 && row<=5) {
            if (!ready() || pending(d)>=0) { error=true; return; }
            if (countRuns(d,1) && !confirm) { editStep=step; confirm=true; return; }
            if (confirm) step=editStep;
            confirm=false;
            int i=row-1, n=int(options[rows[i]].choices.size());
            d["B"][i]=char('0'+(get("B")[i]-'0'+step+n)%n);
            eraseGroup(d,"b.");
            store(p,d);
            previewA=false;
            return;
        }
        if (page==2 && row==0) {
            const auto status=decision(d,ctx);
            if (scaleMode(p)) { go(3,p); return; }
            if (status==REVIEW) { go(0,p); return; }
            if (status!=RECOMMEND) { go(1,p); return; }
            if (snapshot(p)==get("B")) return;
        }
        if (page==2 && row==1 && !canUndo(p)) return;
        if (!confirm) { confirm=true; return; }
        confirm=false;
        if (page==2 && row==2) {
            d["defect"]="1";
            eraseGroup(d,"test.");
            store(p,d);
        } else if (page==2 && row==1) apply(p,get("undo"),true);
        else if (page==1 && row==6) {
            // Return to inheritance where it still resolves to the captured A.
            string code=get("raw");
            if (!valid(code,true)) { error=true; return; }
            for (size_t i=0;i<size(rows);++i)
                if (code[i]=='-' && p.index(rows[i],false)!=get("A")[i]-'0') code[i]=get("A")[i];
            apply(p,code);
        } else apply(p,get("B"));
    }
    void key(Preferences& p,Key k) {
        ++revision;
        error=saved=false;
        if (k==Key::B || k==Key::MENU) {
            if (confirm) confirm=false;
            else open=false;
        } else if (k==Key::L || k==Key::R) go((page+(k==Key::L?3:1))%4,p);
        else if (page==1 && row>=6 && (k==Key::LEFT || k==Key::RIGHT)) {
            row=k==Key::LEFT?6:7; confirm=false;
        } else if (k==Key::UP || k==Key::DOWN) {
            row=(row+(k==Key::UP?-1:1)+length())%length();
            confirm=false;
        } else if (k==Key::Y && (page==0 || page==2) && !confirm) details=!details;
        else if (k==Key::Y && page==1 && ready() && !confirm) { previewA=!previewA; confirm=false; }
        else if (k==Key::A || (page==1 && row>0 && row<=5 && (k==Key::LEFT || k==Key::RIGHT))) {
            try { act(p,k==Key::LEFT?-1:1); }
            catch (...) { error=true; confirm=false; }
        }
    }
    void tap(Preferences& p,int x,int y) {
        if (x<20 || x>=620) return;
        if (y>=12 && y<58) { go((x-20)/150,p); ++revision; }
        else if (y>=424 && y<470) {
            if (x<186) key(p,Key::B);
            else if (x>=425) key(p,Key::A);
            else if (x>=195 && x<415 && (page==0 || page==2 || (page==1 && ready())) && !confirm) key(p,Key::Y);
        }
        else {
            int i=-1;
            Key action=Key::A;
            if (page!=1) {
                if (y<212 || y>=212+49*length() || (y-212)%49>=46) return;
                i=(y-212)/49;
            } else if (y>=66 && y<103 && (!ready() || x<223)) {
                i=0;
            } else if (ready() && y>=108 && y<318 && (y-108)%42<39) {
                i=1+(y-108)/42;
                if (x<404) {
                    row=i; confirm=error=saved=false; ++revision;
                    return;
                }
                action=x<511?Key::LEFT:Key::RIGHT;
            } else if (ready() && y>=325 && y<374 && (x<315 || x>=325)) {
                i=x<315?6:7;
            } else return;
            if (i!=row) confirm=false;
            row=i;
            key(p,action);
        }
    }
};
}
