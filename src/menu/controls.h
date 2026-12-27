// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "learning.h"

namespace peel::lab {
inline constexpr int scaleTop=120,scalePitch=50,scaleHeight=46,minimumRow=3,bottomMinimumRow=4;
inline constexpr int comparePitch=35,compareTop=108,compareCount=int(size(rows));
inline constexpr int compareActions=compareCount+1;
inline int compareMarker(int row) {
    return row==0?73:row>=compareActions?338:compareTop+5+(row-1)*comparePitch;
}
struct Controls {
    bool bottomOption=false;
    bool sensors=false, details=false, open=false, previewA=false, error=false, confirm=false, saved=false;
    int page=0, row=0, revision=0, editStep=1;
    Values data;
    string ctx,trialChange;
    fs::path gameFile;
    bool flipAdvice=false, diagnosis=false;
    bool guided(const Preferences& p) const {
        if(page!=2 || scaleMode(p) || pending(data)>=0)return false;
        bool manual=ready() && get("A")!=get("B") && get("context")==ctx;
        return flipAdvice==manual;
    }
    void start(Preferences& p,const fs::path& rom) {
        *this=Controls{};
        open=true;
        try {
            gameFile=rom;
            p.prepare(rom);
            ctx=context(p,rom);
            data=read(file(p.path));
        } catch (...) { error=true; }
    }
    string get(string k) const { return field(data,k); }
    bool ready() const { return valid(get("A")) && valid(get("B")); }
    int length() const { return page==3?minimumRow+1+int(bottomOption):page==1?(ready()?9:1):page==0 && pending(data)<0?1:3; }
    void go(int tab,const Preferences& p) {
        details=sensors=diagnosis=flipAdvice=false;
        page=tab;
        bottomOption=tab==3 && !p.index(rendererRow,true);
        row=tab==3?scaleMode(p):0;
        confirm=saved=error=false;
    }
    bool store(Preferences& p,Values next) {
        auto path=file(p.path);
        if (!unchanged(path,data) || !save(path,next)) { error=true; return false; }
        data.swap(next);
        saved=true;
        return true;
    }
    string undoCode(const Preferences& p) const {
        auto undo=get("undo"),applied=get("applied"),current=snapshot(p,true);
        // 0.1.7 undo records cover only the original five fields.
        if(undo.size()==5 && applied.size()==5) {
            undo+=current.back();applied+=current.back();
        }
        return valid(undo,true) && applied==current?undo:"";
    }
    bool canUndo(const Preferences& p) const {
        return learning::canUndo(p) || adviceUndoRow(p)>=0 || !undoCode(p).empty();
    }
    void saveAdvice(Preferences& p,const Advice& a,bool undo) {
        int i=undo?adviceUndoRow(p):a.row;
        if(i<0 || read(p.path)!=p.game || read(file(p.path))!=data) {error=true;return;}
        const auto& opt=options[i];
        auto next=p.game;
        if(undo) {
            string old=next.at("advice.old");
            if(old=="-")next.erase(opt.key);else next[opt.key]=old;
            eraseGroup(next,"advice.");
        } else {
            if(a.result!=IMPROVED){error=true;return;}
            eraseGroup(next,"advice.");
            next["advice.key"]=opt.key;
            next["advice.old"]=next.count(opt.key)?next.at(opt.key):"-";
            next["advice.applied"]=next[opt.key]=opt.choices[a.to].value;
        }
        if(!save(p.path,next)){error=true;return;}
        p.game.swap(next);
        saved=true;
    }
    // Persist the recovery point before writing the manual comparison settings.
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
            if (row>=minimumRow) {
                saved=changeMinimum(p,step,row==bottomMinimumRow);
                error=!saved;
                return;
            }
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
                        copyRun(d,sample(which,j),sample(which,j+1));
                    i=2;
                }
                copyRun(d,sample(which,i),"test.");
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
        if (page==1 && row<=6) {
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
        if(page==2 && row==1 && learning::canUndo(p)) {
            if(!confirm){confirm=true;return;}
            confirm=false;
            saved=learning::undo(p);error=!saved;
            if(saved)ctx=context(p,gameFile);
            return;
        }
        if(page==2 && row==1 && adviceUndoRow(p)>=0) {
            if(!confirm){confirm=true;return;}
            confirm=false;saveAdvice(p,Advice{},true);return;
        }
        if(guided(p) && row==0) {
            auto plan=advise(data,ctx,p);
            if(!plan.available()){go(1,p);return;}
            if(!confirm){confirm=true;return;}
            confirm=false;
            Preferences fresh;
            fresh.path=p.path;fresh.game=read(p.path);fresh.prepare(gameFile);
            if(fresh.game!=p.game || read(file(p.path))!=data || context(fresh,gameFile)!=ctx ||
               guideCode(fresh)!=guideCode(p)){error=true;return;}
            if(plan.result==IMPROVED)saveAdvice(p,plan,false);
            else trialChange=plan.change();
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
        } else if (page==2 && row==1) apply(p,undoCode(p),true);
        else if (page==1 && row==7) {
            // Return to inheritance where it still resolves to the captured A.
            string code=get("raw");
            if (!valid(code,true)) { error=true; return; }
            for (size_t i=0;i<size(rows);++i)
                if (code[i]=='-' && p.index(rows[i],false)!=get("A")[i]-'0') code[i]=get("A")[i];
            apply(p,code);
        } else {
            string target=get("B");
            if(!valid(target)) {error=true;return;}
            // Only override settings that actually change, preserving inheritance.
            auto raw=snapshot(p,true),active=snapshot(p);
            for(size_t i=0;i<target.size();++i) if(active[i]==target[i]) target[i]=raw[i];
            apply(p,target);
        }
    }
    void key(Preferences& p,Key k) {
        ++revision;
        error=saved=false;
        if (k==Key::B || k==Key::MENU) {
            if (confirm) confirm=false;
            else open=false;
        } else if(k==Key::X && page==2 && !confirm && !scaleMode(p) && pending(data)<0) {
            flipAdvice=!flipAdvice;row=0;details=sensors=diagnosis=false;
        } else if (k==Key::L || k==Key::R) go((page+(k==Key::L?3:1))%4,p);
        else if (page==1 && row>=7 && (k==Key::LEFT || k==Key::RIGHT)) {
            row=k==Key::LEFT?7:8; confirm=false;
        } else if (k==Key::UP || k==Key::DOWN) {
            row=(row+(k==Key::UP?-1:1)+length())%length();
            confirm=false;
        } else if (k==Key::Y && (page==0 || page==2) && !confirm) {details=!details;sensors=diagnosis=false;}
        else if ((k==Key::LEFT || k==Key::RIGHT) && details && !confirm) {
            int n=p.diagnostics()?3:2;
            int i=((diagnosis?2:sensors?1:0)+(k==Key::RIGHT?1:n-1))%n;
            sensors=i==1;diagnosis=i==2;
        }
        else if (k==Key::Y && page==1 && ready() && !confirm) { previewA=!previewA; confirm=false; }
        else if (k==Key::A || (((page==1 && row>0 && row<=6) || (page==3 && row>=minimumRow)) &&
                               (k==Key::LEFT || k==Key::RIGHT))) {
            try { act(p,k==Key::LEFT?-1:1); }
            catch (...) { error=true; confirm=false; }
        }
    }
    void tap(Preferences& p,int x,int y) {
        if (x<20 || x>=620) return;
        if(page==2 && y>=365 && y<415 && x>=80 && x<560 && !confirm && !details){
            key(p,Key::X);return;
        }
        if (details && !confirm && y>=365 && y<415 && (x<80 || x>=560)) {
            key(p,x<80?Key::LEFT:Key::RIGHT);return;
        }
        if (y>=12 && y<58) { go((x-20)/150,p); ++revision; }
        else if (y>=424 && y<470) {
            if (x<186) key(p,Key::B);
            else if (x>=425) key(p,Key::A);
            else if (x>=195 && x<415 && (page==0 || page==2 || (page==1 && ready())) && !confirm) key(p,Key::Y);
        }
        else {
            int i=-1;
            Key action=Key::A;
            if (page==3) {
                if (y<scaleTop || y>=scaleTop+scalePitch*length() || (y-scaleTop)%scalePitch>=scaleHeight) return;
                i=(y-scaleTop)/scalePitch;
                if (i>=minimumRow) {
                    if (x<404) {
                        row=i; confirm=error=saved=false; ++revision;
                        return;
                    }
                    action=x<511?Key::LEFT:Key::RIGHT;
                }
            } else if (page!=1) {
                if (y<212 || y>=212+49*length() || (y-212)%49>=46) return;
                i=(y-212)/49;
            } else if (y>=66 && y<103 && (!ready() || x<223)) {
                i=0;
            } else if (ready() && y>=compareTop && y<compareTop+comparePitch*compareCount && (y-compareTop)%comparePitch<comparePitch-2) {
                i=1+(y-compareTop)/comparePitch;
                if (x<404) {
                    row=i; confirm=error=saved=false; ++revision;
                    return;
                }
                action=x<511?Key::LEFT:Key::RIGHT;
            } else if (ready() && y>=325 && y<374 && (x<315 || x>=325)) {
                i=x<315?7:8;
            } else return;
            if (i!=row) confirm=false;
            row=i;
            key(p,action);
        }
    }
};
}
