// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <sys/stat.h>
#include "stick-wizard.h"
#include "cheat-entry.h"
#include "recommend.h"
namespace banana { uint32_t readRegionMask(const std::string& path); }

inline bool packageFile(const Item& item) {
    return !strcasecmp(item.file.extension().c_str(),".cia");
}

// File I/O runs outside the display loop. Arguments are never shell commands.
struct LibraryTools {
    StickWizard cal;
    CheatEntry entry;
    bool open=false, package=false, armed=false, restart=false, refresh=false, shareView=false;
    int side=0;
    string qr, finding, card, cardLanguage;
    // Page 6: combos from the settings site, then "share my settings" as the last row.
    vector<peel::recommend::Combo> combos;
    bool fetched=false, undoArmed=false, undoable=false;
    bool community() const {return page==6;}
    int shareRow() const {return int(combos.size());}
    bool showingReport() const {return !qr.empty() || !finding.empty() || shareView;}
    void closeReport() {qr.clear();finding.clear();shareView=false;}
    int page=0, row=0, slot=0, percent=-1, revision=0, fd=-1;
    pid_t child=-1;
    fs::path file;
    string id, key, region, reply, job, notice, reason, backup, kind, version, gate, exported;
    string base="-",update="-",dlc="-";
    uint64_t bytes=0, needed=0, freeBytes=0;
    bool stats=false, interrupted=false;
    bool present=false, sd2=false, autoSave=false;
    int archiveCount=0, archiveIndex=0;
    uint64_t archiveBytes=0;
    string stamp, archiveKind;
    void history(int index=0) {
        page=5; armed=false; archiveIndex=index; archiveCount=0;
        stamp.clear(); archiveKind.clear(); archiveBytes=0;
        run("history");
    }
    struct Content {
        string tid,kind,version,token,name;
        uint64_t bytes=0;
    };
    std::array<Content,4> contents{};
    int total=0;
    int visibleContent() const {return std::clamp(total-offset,0,4);}
    void readContent(std::istringstream& in) {
        notice="error";
        int n,start;
        if(!(in>>n>>start) || n<0 || n>100000 || start<0 || start%4 || start>=std::max(n,1))return;
        for(int i=0;i<std::min(4,n-start);i++) {
            auto& e=contents[i];
            if(!(in>>e.tid>>e.kind>>e.version>>e.bytes>>e.token) || e.tid.size()!=16 ||
               e.token.size()!=64 || !std::getline(in>>std::ws,e.name) || e.name.empty())return;
        }
        offset=start;total=n;row=std::min(row,std::max(0,visibleContent()-1));
        notice.clear();
    }
    void contentPress(Key k) {
        if(k==Key::B || k==Key::MENU) {
            if(armed)armed=false;
            else open=false;
            return;
        }
        if(!visibleContent() || notice=="error")return;
        if(k==Key::A){armed=true;return;}
        if(k==Key::X && armed){armed=false;run("uninstall");return;}
        armed=false;
        int next=offset+row;
        if(k==Key::UP || k==Key::DOWN)next=(next+total+(k==Key::UP?-1:1))%total;
        else if(k==Key::L || k==Key::LEFT)next=offset?offset-4:(total-1)/4*4;
        else if(k==Key::R || k==Key::RIGHT)next=offset+4>=total?0:offset+4;
        else return;
        row=next%4;
        if(next-row!=offset) {
            offset=next-row;total=0;contents={};run("contents");
        }
    }
    struct Cheat {
        string label;
        int lines=0;
        bool enabled=false;
    };
    std::array<Cheat,4> entries{};
    string cheatHash,cheatPath;
    int cheatTotal=0,cheatEnabled=0,offset=0;
    bool cheatList() const {return page==3;}
    bool canCheat() const {return !package && id.size()==16 && id!="0000000000000000";}
    int cheatRows() const {return std::min(4,std::max(0,cheatTotal-offset));}
    void readCheats(std::istringstream& in) {
        notice="error";
        cheatTotal=0;
        int n,active,baseRow;
        if (!(in>>n>>active>>baseRow>>cheatHash) || n<0 || n>4096 || active<0 || active>n ||
            baseRow!=offset || baseRow>=std::max(n,1) || (n && cheatHash.size()!=64)) return;
        std::getline(in>>std::ws,cheatPath);
        for(int i=0;i<std::min(4,n-baseRow);i++) {
            auto& e=entries[i];
            if (!(in>>e.enabled>>e.lines) || !std::getline(in>>std::ws,e.label) || e.label.empty()) return;
        }
        cheatTotal=n;cheatEnabled=active;
        row=std::min(row,std::max(0,cheatRows()-1));
        notice=job=="cheats"?"":"ok";
    }
    void cheatPress(Key k) {
        if(k==Key::B || k==Key::MENU) {
            if(armed) {armed=false;return;}
            page=0;row=2;notice.clear();reason.clear();return;
        }
        if(k==Key::X && notice!="error" && cheatTotal<4096) {
            armed=false; notice.clear();reason.clear();entry.start(cheatTotal+1);return;
        }
        if(!cheatRows() || notice=="error") return;
        notice.clear();
        if(k==Key::Y && cheatEnabled) {
            if(armed) {armed=false;run("cheats-off");}
            else armed=true;
            return;
        }
        armed=false;
        if(k==Key::A) {run("cheat-toggle");return;}
        int next=offset+row;
        if(k==Key::L || k==Key::LEFT) next=offset?offset-4:(cheatTotal-1)/4*4;
        else if(k==Key::R || k==Key::RIGHT) next=offset+4>=cheatTotal?0:offset+4;
        else if(k==Key::UP || k==Key::DOWN)
            next=(next+cheatTotal+(k==Key::UP?-1:1))%cheatTotal;
        else return;
        row=next%4;
        if(next-row!=offset) {
            offset=next-row;entries={};run("cheats");
        }
    }
    bool busy() const {return fd>=0;}
    int count() const {return cheatList()?cheatRows():community()?shareRow()+1:(page==1 || page==5 || page==2)?4:package?1:canCheat()?4:2;}
    bool gameSave() const {return !package && id.rfind("00040000",0)==0;}
    bool stateSave() const {return !package && key.size()==16;}
    static string regions(uint32_t mask) {
        string s;
        static const char* r[]={"JP","US","EU","AU","CN","KR","TW"};
        for (int i=0;i<7;++i) if (mask&(1u<<i)) s+=(s.empty()?"":" / ")+string(r[i]);
        return s.empty()?"—":s;
    }
    void run(string op) {
        if (busy()) return;
        notice.clear(); reason.clear(); reply.clear(); percent=-1;
        job=op;
        int p[2];
        if (pipe2(p,O_CLOEXEC)<0) {notice="error";return;}
        vector<string> args={"/usr/bin/python3","-IB","./manage.py",op,id,key,
                              std::to_string(slot),file.string(),id+"-"+version+"-"+std::to_string(needed)};
        if(page==5) {
            args[7]=sd2?"2":"1";
            args[8]=op=="history"?std::to_string(archiveIndex):stamp;
        }
        if(page==4) {
            args[6]=std::to_string(offset);
            if(op=="uninstall") {
                args[4]=contents[row].tid;
                args[8]=contents[row].token;
            }
        }
        if(cheatList()) {
            args[6]=std::to_string(offset+row);
            args[8]=cheatHash;
            if(op=="cheat-add") {
                args[6]=std::to_string(cheatTotal);
                args[7]=entry.label()+":"+entry.code;
            }
        }
        if(op=="share") {args[5]=cardLanguage;args[7]=card;}
        vector<char*> argv;
        for(auto& s:args) argv.push_back(s.data());
        argv.push_back(nullptr);
        posix_spawn_file_actions_t io;
        posix_spawn_file_actions_init(&io);
        posix_spawn_file_actions_adddup2(&io,p[1],STDOUT_FILENO);
        int rc=posix_spawn(&child,argv[0],&io,nullptr,argv.data(),environ);
        posix_spawn_file_actions_destroy(&io);
        close(p[1]);
        if(rc) {close(p[0]);notice="error";return;}
        fd=p[0]; fcntl(fd,F_SETFL,O_NONBLOCK);
    }
    void drain() {
        char buf[512];
        for (;;) {
            ssize_t n=read(fd,buf,sizeof buf);
            if(n<0 && errno==EINTR) continue;
            if(n<0 && errno==EAGAIN) return;
            if(n<=0) break;
            if (reply.size()<32768) reply.append(buf,n);
            size_t e;
            while(reply.rfind("progress ",0)==0 && (e=reply.find('\n'))!=string::npos) {
                percent=std::clamp(atoi(reply.c_str()+9),0,100);
                reply.erase(0,e+1);
            }
        }
        close(fd); fd=-1;
        int status=0;
        pid_t got;
        do {got=waitpid(child,&status,0);} while(got<0 && errno==EINTR);
        child=-1;
        std::istringstream in(reply);
        string cmd; in>>cmd;
        if(cmd=="error") {
            in>>reason;
            // The file can change between review and confirmation. Require a fresh review.
            if(package && (reason=="encrypted_tmd" || reason=="encrypted_ncch")) gate=reason;
            notice="error";
            return;
        }
        if(got<0 || status!=0) {notice="error";return;}
        if(cmd=="contents" && page==4 && job=="contents"){readContent(in);return;}
        if(cmd=="cheats" && cheatList()) {
            if(job=="cheat-add"){offset=cheatTotal/4*4;row=cheatTotal%4;}
            readCheats(in);
            if(job=="cheat-add" && notice=="ok")entry=CheatEntry{};
            return;
        }
        if(cmd=="cia" && in>>id>>version>>kind>>needed>>freeBytes>>gate>>base>>update>>dlc) return;
        if(cmd=="titles" && in>>base>>update>>dlc) return;
        if(cmd=="history" && page==5) {
            if(!(in>>archiveCount>>archiveIndex>>stamp>>archiveBytes>>archiveKind>>autoSave)) {
                archiveCount=0;notice="error";
            }
            return;
        }
        if(cmd=="save" && in>>present>>backup) return;
        if(cmd=="exported" && in>>exported) {
            notice="exported";
            string bits;
            closeReport();
            if(in>>side>>bits) {
                if(side>=21 && side<=161 && bits.size()==size_t(side*side) &&
                   bits.find_first_not_of("01")==string::npos) qr=std::move(bits);
                in>>finding;
            }
            return;
        }
        if(cmd=="shared" && job=="share" && in>>exported) {
            notice="shared";
            string bits;
            closeReport();
            shareView=true;
            if(in>>side>>bits && side>=21 && side<=161 && bits.size()==size_t(side*side) &&
               bits.find_first_not_of("01")==string::npos) qr=std::move(bits);
            return;
        }
        if(cmd=="recommend" && job=="recommend" && community()) {
            fetched=true;
            if(!peel::recommend::parse(in,combos)) {combos.clear();notice="error";reason="invalid";}
            row=0;
            return;
        }
        if(cmd=="dsp" && job=="opendsp") {
            string result;in>>result;
            notice=result=="ready"?"dsp-ready":result=="new"?"dsp-new":result=="kept"?"dsp-kept":"error";
            return;
        }
        if(cmd=="installed") {restart=true;return;}
        if(cmd=="ok") {
            refresh=true;
            if(page==5) {
                if(job=="copy-backup" && sd2)sd2=false;
                history();notice="ok";return;
            }
            run("status"); notice="ok";return;
        }
        notice="error";
    }
    void selectPage(int i) {
        stats=false;row=0; page=i; notice.clear(); reason.clear(); armed=false;
        if(page==1) {present=false;backup.clear();run("status");}
        if(page==0 && package) {gate.clear();run("inspect");}
        if(page==0 && gameSave()) run("titles");
    }
    void show(const Item* item,const slot_set& slots,int initial=0) {
        *this=LibraryTools{};
        open=true;
        if(initial==4){page=4;run("contents");return;}
        if(!item) {selectPage(2);return;}
        package=packageFile(*item);
        file=item->file;
        std::error_code ec;
        auto size=fs::file_size(file,ec);
        if(!ec) bytes=size;
        if(!package) {
            auto title=banana::read3dsProgramId(file);
            if(title) {
                char hex[17];snprintf(hex,sizeof hex,"%016llX",(unsigned long long)title);id=hex;
            }
            region=regions(banana::readRegionMask(file));
            key=fs::path(slots.item[0].path).stem().string();
            if (!gameSave()) slot=slots.latest<0?1:slots.latest+1;
        }
        if(initial==3 && canCheat()){page=3;run("cheats");}
        else selectPage(initial==1 && (gameSave() || stateSave())?1:0);
    }
    // A compatibility preset is local to the ROM. Only restore values still owned by it.
    static bool preset(const peel::Preferences& p) {return p.game.count("compat015.active")!=0;}
    static bool profile(peel::Preferences& p) {
        auto next=p.game;
        bool undo=preset(p);
        for (auto entry: {std::pair<string,string>{"peel_resolution","1"},
                         {"peel_dynamic_scale","off"},{"peel_upscaling","off"},{"peel_shader_freeze","wait"},
                         {"peel_texture_sampling","GameControlled"}}) {
            auto k=entry.first, old="compat015."+k;
            if(!undo) {
                next[old]=next.count(k)?next.at(k):"-";
                next[k]=entry.second;
            } else {
                if(next.count(k) && next.at(k)==entry.second && next.count(old)) {
                    if(next[old]=="-") next.erase(k);
                    else next[k]=next[old];
                }
                next.erase(old);
            }
        }
        if (undo) next.erase("compat015.active"); else next["compat015.active"]="1";
        if(peel::read(p.path)!=p.game || !peel::save(p.path,next)) return false;
        p.game=std::move(next); return true;
    }
    void openCommunity(const peel::Preferences& prefs) {
        page=6;row=0;armed=undoArmed=fetched=false;combos.clear();notice.clear();reason.clear();
        undoable=peel::recommend::undoable(prefs);
        run("recommend");
    }
    void startShare(peel::Preferences& prefs) {
        try {card=peel::share::card(prefs,file);} catch(...) {notice="error";return;}
        // The form opens in the library's language.
        cardLanguage=prefs.interfaceLanguage();
        run("share");
    }
    void communityPress(Key k,peel::Preferences& prefs) {
        if(k==Key::B || k==Key::MENU) {
            if(armed) {armed=undoArmed=false;return;}
            page=0;row=3;notice.clear();reason.clear();return;
        }
        if(k==Key::UP || k==Key::DOWN) {
            armed=undoArmed=false;notice.clear();row=(row+count()+(k==Key::UP?-1:1))%count();return;
        }
        if(k==Key::X && undoable) {
            if(armed && undoArmed) {
                armed=undoArmed=false;
                notice=peel::recommend::undo(prefs)?"undone":"error";
                undoable=peel::recommend::undoable(prefs);
            } else {armed=undoArmed=true;notice.clear();}
            return;
        }
        if(k!=Key::A) return;
        if(row==shareRow()) {armed=undoArmed=false;startShare(prefs);return;}
        if(undoArmed) {armed=undoArmed=false;return;}
        if(!armed) {armed=true;notice.clear();return;}
        armed=false;
        notice=peel::recommend::apply(prefs,combos[row])?"applied":"error";
        undoable=peel::recommend::undoable(prefs);
    }
    void press(Key k,peel::Preferences& prefs) {
        if(busy()) return;
        if(showingReport()) {
            if(k==Key::B || k==Key::MENU || k==Key::A) closeReport();
            return;
        }
        ++revision;
        if(cal.active) {cal.press(k,notice);return;}
        if(entry.open) {
            if(entry.press(k))run("cheat-add");
            if(!entry.open && notice=="error") {offset=row=0;run("cheats");}
            else if(!entry.review && notice=="error")notice.clear();
            return;
        }
        if(page==0 && !package && !armed && k==Key::X){stats=!stats;return;}
        if(page==1 && k==Key::X && !armed) {
            sd2=false;row=0;autoSave=false;history();return;
        }
        if(page==5) {
            if(k==Key::B || k==Key::MENU) {
                if(armed)armed=false;else selectPage(1);
            } else if(k==Key::UP || k==Key::DOWN) {
                armed=false;notice.clear();row=(row+count()+(k==Key::DOWN?1:-1))%count();
            } else if(!armed && k==Key::X) {
                sd2=!sd2;row=0;history();
            } else if(!row && archiveCount && (k==Key::LEFT || k==Key::RIGHT || k==Key::A || k==Key::L || k==Key::R)) {
                history(archiveIndex+((k==Key::L || k==Key::LEFT)?-1:1));
            } else if(k==Key::A && row && (row==3?(!slot && !sd2 && notice!="error"):(archiveCount && (row==2 || !sd2)))) {
                if(!armed){armed=true;notice.clear();}
                else {armed=false;run(row==1?"restore-selected":row==2?"copy-backup":"auto-toggle");}
            }
            return;
        }
        if(page==4){contentPress(k);return;}
        if(community()) {communityPress(k,prefs);return;}
        if(cheatList()) {cheatPress(k);return;}
        if(page==0 && row==2 && canCheat() && k==Key::A) {
            page=3;offset=row=cheatTotal=cheatEnabled=0;armed=false;
            cheatHash.clear();cheatPath.clear();entries={};
            run("cheats");return;
        }
        if(page==0 && row==3 && canCheat() && k==Key::A) {openCommunity(prefs);return;}
        if(k==Key::B || k==Key::MENU) {
            if(armed) armed=false; else open=false;
            return;
        }
        if(k==Key::L || k==Key::R) {
            int d=k==Key::L?2:1;
            int next=(page+d)%3;
            if(next==1 && !gameSave() && !stateSave()) next=(next+d)%3;
            if(file.empty() || package) return;
            selectPage(next);return;
        }
        if(k==Key::UP || k==Key::DOWN) {
            armed=false;notice.clear();row=(row+count()+(k==Key::UP?-1:1))%count();return;
        }
        if(page==1 && row==0 && (k==Key::LEFT || k==Key::RIGHT || k==Key::A)) {
            int lo=gameSave()?0:1,n=stateSave()?6-lo:1;
            slot=lo+(slot-lo+n+(k==Key::LEFT?-1:1))%n;
            selectPage(1);return;
        }
        if(k!=Key::A) return;
        if(page==2 && row==3) {notice.clear();cal.start();return;}
        if(page==2 && row==0) {run("export");return;}
        if(page==0 && package && gate!="ready") return;
        if(page==1 && (row==2?(backup.empty() || backup=="-"):!present)) return;
        if(!armed) {armed=true;notice.clear();return;}
        armed=false;
        if(page==1) {run(row==1?"backup":row==2?"restore":"remove");return;}
        if(page==2 && row==2) {run("opendsp");return;}
        if(page==2) {restart=true;return;}
        if(package) {run("install");return;}
        if(row==0) notice=profile(prefs)?"ok":"error";
        else {
            auto copy=prefs.game;
            copy["peel_right_stick"]=prefs.index(peel::stickRow,true)==2?"c_stick_and_touchscreen":"c_stick";
            if(peel::read(prefs.path)==prefs.game && peel::save(prefs.path,copy)) {prefs.game=std::move(copy);notice="ok";}
            else notice="error";
        }
    }
    void tap(int x,int y,peel::Preferences& p) {
        if(busy() || x<22 || x>=618) return;
        if(entry.open) { press(entry.tap(x,y),p);return; }
        if(cal.active) {
            if(y>=416 && y<472) {
                if(x<203) press(Key::B,p);
                else if(x>=209 && x<369) press(Key::X,p);
                else if(x>=375) press(Key::A,p);
            }
            return;
        }
        if(showingReport()) {if(y>=416 && y<472) closeReport();return;}
        if(page==4 && y>=70) {
            if(y>=416 && y<472) {
                if(x<203)press(Key::B,p);
                else if(armed && x>=209 && x<369)press(Key::X,p);
                else if(!armed && x>=375)press(Key::A,p);
            } else if(y>=88 && y<88+visibleContent()*62 && (y-88)%62<54) {
                row=(y-88)/62;armed=false;++revision;
            }
            return;
        }
        if(y>=14 && y<70) {
            if(x<100) press(Key::L,p);
            if(x>=540) press(Key::R,p);
        } else if(y>=416 && y<472) {
            if(cheatList()) {
                if(x<155)press(Key::B,p);
                else if(x>=163 && x<294)press(Key::X,p);
                else if(x>=302 && x<456)press(Key::Y,p);
                else if(x>=464)press(Key::A,p);
                return;
            }
            if(x<203) press(Key::B,p);
            if((page==1 || page==5 || (page==0 && !package) || (community() && undoable)) && x>=209 && x<369)press(Key::X,p);
            if(x>=375) press(Key::A,p);
        } else if(y>=88 && y<88+count()*62 && (y-88)%62<54) {
            int target=(y-88)/62;
            if(cheatList() && notice=="error") return;
            if(target!=row) {armed=false;notice.clear();}
            row=target;
            press((page==1 || page==5) && !row && x<320?Key::LEFT:Key::A,p);
        }
    }
};
