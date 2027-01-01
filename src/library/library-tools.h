// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <sys/stat.h>
#include "stick-wizard.h"
#include "cheat-entry.h"
#include "builtin-cheats.h"
#include "console-info.h"
namespace banana {
    uint32_t readRegionMask(const std::string& path);
    std::string readProductCode(const std::string& path, uint64_t* programId=nullptr);
}

inline bool packageFile(const Item& item) {
    return !strcasecmp(item.file.extension().c_str(),".cia");
}

// File I/O runs outside the display loop. Arguments are never shell commands.
struct LibraryTools {
    StickWizard cal;
    CheatEntry entry;
    // Page 8: console name and Play Coins (#55). typing asks the catalog for the keyboard.
    peel::ConsoleInfo console;
    int typing=0;
    // Without manage.py the pages and rows behind it are left out, see also Catalog::Hub.
#ifdef PEEL_NO_HELPER
    static constexpr bool helper=false;
#else
    static constexpr bool helper=true;
#endif
    bool open=false, package=false, armed=false, restart=false, refresh=false;
    int side=0;
    string qr, finding;
    bool showingReport() const {return !qr.empty() || !finding.empty();}
    void closeReport() {qr.clear();finding.clear();}
    int page=0, row=0, slot=0, percent=-1, revision=0, fd=-1;
    pid_t child=-1;
    fs::path file;
    string id, key, release, reply, job, notice, reason, backup, kind, version, gate, exported;
    bool builtIn=false;
    bool homebrew=false; // read from the file header in show()
    string base="-",update="-",dlc="-";
    uint64_t bytes=0, needed=0, freeBytes=0;
    uint32_t regionMask=0;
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
    // ROM trash (#60). Page 6 confirms one move, page 7 lists both cards.
    struct Trashed {
        string id,path,name;
        int card=0;
        uint64_t bytes=0;
        string source() const {return "SD "+std::to_string(card)+"  /  "+path;}
        string date() const {
            return id.substr(0,4)+"-"+id.substr(4,2)+"-"+id.substr(6,2)+" "+id.substr(9,2)+":"+id.substr(11,2);
        }
    };
    std::array<Trashed,4> trashed{};
    bool removed=false;      // the game left the library, reload it now
    string trashNotice;      // result of the last action, kept while the list reloads
    string restoredKey;      // profile key of the last restored game, reload when the page closes
    int visibleTrash() const {return std::clamp(total-offset,0,4);}
    bool trashReady() const {return !busy() && visibleTrash() && !(notice=="error" && job=="trash-list");}
#ifdef PEEL_GAME_FOLDERS
    bool ownFolder=false;
#endif
    // Installed titles and CIA packages have their own management.
    bool canTrash() const {
#ifdef PEEL_GAME_FOLDERS
        if(ownFolder)return false; // manage.py knows roms/3ds only
#endif
        if(package || builtIn || !helper)return false;
        string ext=file.extension();
        for(auto e:{".3ds",".cci",".cxi",".3dsx",".zcci"})if(!strcasecmp(ext.c_str(),e))return true;
        return false;
    }
    int trashRow() const {return canTrash()?(canCheat()?3:2):-1;}
    void readTrash(std::istringstream& in) {
        notice="error";
        int n,start;
        if(!(in>>n>>start) || n<0 || n>100000 || start<0 || start%4 || start>=std::max(n,1))return;
        peel::Values names;
        try{names=peel::read(peel::namesPath);}catch(...){}
        std::array<Trashed,4> next{};
        for(int i=0;i<std::min(4,n-start);++i) {
            auto& e=next[i];
            if(!(in>>e.card>>e.id>>e.bytes) || e.card<1 || e.card>2 || e.id.size()!=28 ||
               !std::getline(in>>std::ws,e.path) || e.path.empty())return;
            e.name=peel::displayName(names,peel::profile(e.source()).stem().string());
            if(e.name.empty())e.name=fs::path(e.path).stem().string();
        }
        trashed=std::move(next);offset=start;total=n;
        row=std::min(row,std::max(0,visibleTrash()-1));
        notice=trashNotice;trashNotice.clear();
    }
    bool consoleReady() const {return row?console.coins>=0:!console.name.empty();}
    void consoleDone(bool ok) {notice=ok?"ok":"error";++revision;}
    void consolePress(Key k) {
        if(k==Key::B || k==Key::MENU) {open=false;return;}
        if(k==Key::UP || k==Key::DOWN) {row^=1;notice.clear();return;}
        if(!consoleReady())return;
        if(k==Key::A) {notice.clear();typing=row+1;}
        else if(!row && k==Key::X)consoleDone(console.setName({},true));
        else if(row && (k==Key::LEFT || k==Key::RIGHT)) {
            int next=std::clamp(console.coins+(k==Key::LEFT?-10:10),0,console.coinLimit);
            if(next!=console.coins)consoleDone(console.setCoins(next));
        }
    }
    void consoleTap(int x,int y,peel::Preferences& p) {
        if(y>=416 && y<472) {
            if(x<203)press(Key::B,p);
            else if(x>=209 && x<369)press(Key::X,p);
            else if(x>=375)press(Key::A,p);
        } else if(y>=88 && y<88+2*104 && (y-88)%104<94) {
            int target=(y-88)/104;
            if(target!=row) {row=target;notice.clear();++revision;}
            else if(row && x>=390 && x<460)press(Key::LEFT,p);
            else if(row && x>=548)press(Key::RIGHT,p);
            else press(Key::A,p);
        }
    }
    void trashPress(Key k) {
        const bool leave=k==Key::B || k==Key::MENU;
        if(page==6) {
            // A opens this page, so a repeated A can never confirm the move.
            if(leave) {armed=false;page=0;row=trashRow();notice.clear();reason.clear();}
            else if(k==Key::X && armed) {armed=false;run("trash-move");}
            return;
        }
        if(leave) {
            if(armed)armed=false;else open=false;
            return;
        }
        if(!trashReady())return;
        if(armed) {
            if(k==Key::X)return;
            armed=false;
            if(k==Key::Y)run("trash-erase");
            return;
        }
        if(k==Key::X) {armed=true;notice.clear();return;}
        if(k==Key::A) {run("trash-restore");return;}
        int next=offset+row;
        if(k==Key::UP || k==Key::DOWN)next=(next+total+(k==Key::UP?-1:1))%total;
        else if(k==Key::L || k==Key::LEFT)next=offset?offset-4:(total-1)/4*4;
        else if(k==Key::R || k==Key::RIGHT)next=offset+4>=total?0:offset+4;
        else return;
        notice.clear();reason.clear();
        row=next%4;
        if(next-row!=offset) {offset=next-row;total=0;trashed={};run("trash-list");}
    }
    void trashTap(int x,int y,peel::Preferences& p) {
        if(y>=416 && y<472) {
            if(x<203)press(Key::B,p);
            else if(x>=209 && x<369)press(Key::X,p);
            else if(x>=375)press(page==7 && armed?Key::Y:Key::A,p);
        } else if(page==7 && y>=14 && y<70) {
            if(x<100)press(Key::L,p);
            else if(x>=540)press(Key::R,p);
        } else if(page==7 && trashReady() && y>=88 && y<88+visibleTrash()*62 && (y-88)%62<54) {
            row=(y-88)/62;armed=false;notice.clear();++revision;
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
    bool canCheat() const {return helper && !package && id.size()==16 && id!="0000000000000000";}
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
        notice=job=="cheats" || job=="cheat-open"?"":"ok";
        readAdopted(in);
    }
    // Optional last line "adopted <on> <off> <moved>": a change took over outside edits (S30).
    bool adoptedNote=false;
    void readAdopted(std::istringstream& in) {
        string w;
        if(in>>w && w=="adopted") {adoptedNote=true;errMarker=false;}
    }
    // Built-in tab (#51). manage.py reads runtime/cheats.db, the library keeps 4 rows.
    struct DbCheat {
        string status,ver,flags,warn,id,cat,name;
        int lines=0;
        bool enabled=false;
        bool flag(char f) const {return flags.find(f)!=string::npos;}
    };
    std::array<DbCheat,4> dbRows{};
    TitleSearch dbSearch;
    bool dbPresent=false,dbTab=false,dbSearching=false,dbKeys=false,errMarker=false;
    bool builtinOn=true;  // the master switch as last seen by a key press or page entry
    int myCount=0,dbCount=0,dbShown=0,dbEnabled=0,dbTotal=0,dbGone=0,dbChanged=0;
    string tabChoice="-",dbVer="-",dbInstalled="-",dbUpdate="-",cheatErr="-",dbHash,dbCat="all",dbQuery,draft;
    string armedFor;  // "all-off" or the ID of the cheat waiting for a second A
    vector<string> dbCats{"all"};
    bool dbList() const {return cheatList() && dbTab;}
    int dbRowsShown() const {return std::min(4,std::max(0,dbShown-offset));}
    // A refused toggle keeps the list usable. Other errors need the page reopened.
    bool dbUsable() const {return notice!="error" || reason=="limit" || reason=="inmine";}
    bool filtered() const {return dbCat!="all" || !dbQuery.empty();}
    string dbFilter() const {return filtered()?"c="+(dbCat=="all"?string():dbCat)+";q="+dbQuery:"-";}
    void disarm() {armed=false;armedFor.clear();}
    void openCheats() {
        page=3;offset=row=cheatTotal=cheatEnabled=0;disarm();
        cheatHash.clear();cheatPath.clear();entries={};dbRows={};dbShown=dbEnabled=0;dbHash.clear();
        std::error_code ec;
        dbPresent=fs::exists("runtime/cheats.db",ec);
        run("cheat-open");
    }
    void readOpen(std::istringstream& in) {
        notice="error";
        string tab,next;
        if(!(in>>myCount>>dbCount>>dbVer>>dbInstalled>>cheatErr>>tab) || (tab!="my" && tab!="db")) return;
        errMarker=cheatErr!="-";
        dbTab=tab=="db" && dbPresent;
        if(dbPresent) tabChoice=dbTab?"db":"my";
        in>>next;
        if(next=="cheats") readCheats(in);
        else if(next=="dbcheats") readDb(in);
        else if(next=="error") in>>reason;
    }
    void readDb(std::istringstream& in) {
        notice="error";
        int shown,enabled,start,total,gone,changed;
        string hash,ver,installed,cat,update,line;
        if(!(in>>shown>>enabled>>start>>hash>>ver>>total>>installed>>gone>>cat>>changed>>update) ||
           shown<0 || total<shown || total>4096 || enabled<0 || enabled>64 || start<0 || start%4 ||
           start>=std::max(shown,1) || hash.size()!=64 || gone<0 || changed<0 || ver.size()>16) return;
        std::getline(in,line);
        if(!std::getline(in,line) || line.rfind("cats ",0)) return;
        vector<string> cats;
        std::istringstream list(line.substr(5));
        for(string kv;list>>kv;) {
            auto code=kv.substr(0,kv.find(':'));
            if(std::find(std::begin(peel::cheats::codes),std::end(peel::cheats::codes),code)==std::end(peel::cheats::codes)) return;
            cats.push_back(code);
        }
        if(cats.empty() || cats[0]!="all") return;
        std::array<DbCheat,4> rows{};
        for(int i=0;i<std::min(4,shown-start);++i) {
            auto& e=rows[i];
            if(!(in>>e.enabled>>e.lines>>e.status>>e.ver>>e.flags>>e.warn>>e.id>>e.cat) || e.id.size()!=8 ||
               e.cat=="all" || e.cat=="keys" ||
               std::find(std::begin(peel::cheats::codes),std::end(peel::cheats::codes),e.cat)==std::end(peel::cheats::codes) ||
               !std::getline(in>>std::ws,e.name) || e.name.empty()) return;
            if(e.flags=="-") e.flags.clear();
        }
        dbRows=rows;dbCats=cats;dbHash=hash;dbVer=ver;dbInstalled=installed;dbUpdate=update;dbCat=cat;
        dbShown=shown;dbEnabled=enabled;dbTotal=total;dbGone=gone;dbChanged=changed;offset=start;
        row=std::min(row,std::max(0,dbRowsShown()-1));
        notice=job=="dbcheats" || job=="cheat-open" || job=="dbcheat-ack"?"":"ok";
        // A successful change ran compose, which removes the .err marker.
        if(job=="dbcheat-toggle" || job=="dbcheats-off") errMarker=false;
        readAdopted(in);
    }
    // The selected row counts as viewed (2.3): store the new code hash of a changed cheat.
    void ackSelected() {
        if(job!="dbcheat-ack" && notice!="error" && builtinOn && dbList() && dbRowsShown() &&
           dbRows[row].enabled && dbRows[row].flag('c')) run("dbcheat-ack");
    }
    void showTab(bool db) {
        disarm();notice.clear();reason.clear();
        dbTab=db;tabChoice=db?"db":"my";offset=row=0;entries={};dbRows={};
        run(db?"dbcheats":"cheats");
    }
    void clearFilter() {
        dbCat="all";dbQuery.clear();offset=row=0;disarm();run("dbcheats");
    }
    // SELECT: only categories with hits in this title, wrapping back to All.
    void nextCategory() {
        auto it=std::find(dbCats.begin(),dbCats.end(),dbCat);
        dbCat=it==dbCats.end() || ++it==dbCats.end()?"all":*it;
        offset=row=0;disarm();run("dbcheats");
    }
    void openSearch() {
        disarm();
        if(!dbKeys) {run("dbkeys");return;}  // the reply opens the keyboard
        draft=dbQuery;dbSearch.cursor=0;dbSearching=true;
    }
    void searchPress(Key k) {
        auto letters=rnds::utf8to32(draft);
        switch(k) {
            case Key::A: if(letters.size()<32) letters+=dbSearch.alphabet[dbSearch.cursor]; break;
            case Key::X: if(!letters.empty()) letters.pop_back(); break;
            case Key::Y: letters.clear(); break;
            case Key::B: case Key::MENU: dbSearching=false; return;
            case Key::START: case Key::SELECT:
                // An empty query clears the search.
                dbSearching=false;dbQuery=draft;offset=row=0;run("dbcheats");return;
            default: dbSearch.move(k); return;
        }
        draft=TitleSearch::utf8(letters);
    }
    void searchTap(int x,int y) {
        if(y>=18 && y<75 && x>460) searchPress(Key::X);
        else if(y>=88 && y<136 && dbSearch.pages()>1) {
            if(x<108) searchPress(Key::L); else if(x>=532) searchPress(Key::R);
        } else if(y>=146 && y<378 && x>=25 && x<610) {
            int i=dbSearch.cursor/TitleSearch::page*TitleSearch::page+(y-146)/58*9+(x-25)/65;
            if(i<int(dbSearch.alphabet.size())) {dbSearch.cursor=i;searchPress(Key::A);}
        } else if(y>=391 && y<456) searchPress(x<188?Key::B:x<352?Key::Y:Key::START);
    }
    void builtinPress(Key k,peel::Preferences& prefs) {
        if(k==Key::START) {
            disarm();notice.clear();reason.clear();
            if(!prefs.changeGlobal("peel_builtin_cheats",prefs.builtinCheats()?"off":"")) {notice="error";reason="storage";}
            builtinOn=prefs.builtinCheats();
            return;
        }
        if(!prefs.builtinCheats() || dbVer=="-" || !dbUsable()) return;
        if(k==Key::SELECT) {nextCategory();return;}
        if(k==Key::X) {openSearch();return;}
        if(k==Key::Y) {
            if(armed && armedFor=="all-off") {disarm();run("dbcheats-off");}
            else if(armed) disarm();
            else if(dbEnabled) {armed=true;armedFor="all-off";notice.clear();reason.clear();}
            return;
        }
        if(!dbRowsShown()) return;
        if(k==Key::A) {
            const auto& e=dbRows[row];
            // Turning off never asks. Ask once for the risk notice, a missing update or a report.
            bool ask=!e.enabled && (!prefs.cheatNotice() || e.warn=="2" || e.status=="R");
            if(armed && armedFor!=e.id) {disarm();return;}
            if(ask && !armed) {armed=true;armedFor=e.id;notice.clear();reason.clear();return;}
            if(ask && !prefs.cheatNotice()) prefs.changeGlobal("peel_cheat_notice","1");
            disarm();run("dbcheat-toggle");return;
        }
        int next=offset+row;
        if(k==Key::LEFT) next=offset?offset-4:(dbShown-1)/4*4;
        else if(k==Key::RIGHT) next=offset+4>=dbShown?0:offset+4;
        else if(k==Key::UP || k==Key::DOWN) next=(next+dbShown+(k==Key::UP?-1:1))%dbShown;
        else return;
        disarm();notice.clear();reason.clear();
        row=next%4;
        if(next-row!=offset) {offset=next-row;dbRows={};run("dbcheats");}
        // Viewing a changed cheat stores its new code hash (clears the * mark).
        else if(dbRows[row].flag('c') && dbRows[row].enabled) run("dbcheat-ack");
    }
    void cheatPress(Key k,peel::Preferences& prefs) {
        builtinOn=prefs.builtinCheats();
        if(k==Key::B || k==Key::MENU) {
            if(armed) {disarm();return;}
            page=0;row=2;notice.clear();reason.clear();return;
        }
        if(dbPresent && (k==Key::L || k==Key::R)) {showTab(!dbTab);return;}
        if(dbTab) {builtinPress(k,prefs);return;}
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
    int count() const {return cheatList()?(dbTab?dbRowsShown():cheatRows()):(page==1 || page==5 || page==2)?(page==2 && !helper?2:4):package?1:(canCheat()?3:2)+canTrash();}
    // Rows of page 2: report, displays, OpenDSP, stick. The helper makes the first and the third.
    static constexpr int stickRow=helper?3:1;
    int deviceRow() const {return helper?row:row?3:1;}
    bool gameSave() const {return helper && !package && id.rfind("00040000",0)==0;}
    bool stateSave() const {return helper && !package && key.size()==16;}
    // SMDH region lock. All seven regions set means the title is region free.
    static bool regionFree(uint32_t mask) {return (mask&0x7f)==0x7f;}
    static string regions(uint32_t mask) {
        string s;
        static const char* r[]={"JP","US","EU","AU","CN","KR","TW"};
        for (int i=0;i<7;++i) if (mask&(1u<<i)) s+=(s.empty()?"":"/")+string(r[i]);
        return s.empty()?"—":s;
    }
    // Original release region from the product code, e.g. "CTR-P-ABCE" -> "US". The lock is separate.
    // Empty when it cannot be judged: no application Title ID, homebrew or an unknown code.
    static string releaseRegion(const string& code,const string& title) {
        if(title.rfind("00040000",0) && title.rfind("00040002",0)) return "";
        if(code.size()!=10 || (code.compare(0,4,"CTR-") && code.compare(0,4,"KTR-")) ||
           (code[4]!='P' && code[4]!='N') || code[5]!='-' || code=="CTR-P-CTAP") return "";  // CTAP: SDK default
        for(int i=6;i<10;++i) if(!((code[i]>='A' && code[i]<='Z') || (code[i]>='0' && code[i]<='9'))) return "";
        char c=code[9];
        if(c=='J') return "JP";
        if(c=='E') return "US";
        if(c=='U') return "AU";
        if(c=='K') return "KR";
        if(c=='C') return "CN";
        if(c=='W') return "TW";
        if(c=='A') return "ALL";
        if(strchr("PDFHIRSVXYZ",c)) return "EU";  // Europe and its language releases
        return "";
    }
    // Homebrew only when the file says so: a .3dsx, the SDK default product code, a CTR-H code or a
    // Title ID from the prototype and developer range. Anything unclear stays an ordinary game:
    // some dumps of released games carry a blank or rewritten code such as 000-0-0000.
    static bool homebrewCode(const string& code,uint64_t title) {
        if(title>>32==0x00040000 && ((title>>8)&0xfffff)>=0xff000)return true;
        return code=="CTR-P-CTAP" || code.compare(0,6,"CTR-H-")==0;
    }
    static bool homebrewFile(const fs::path& file) {
        if(!strcasecmp(file.extension().c_str(),".3dsx"))return true;
        uint64_t title=0;
        const auto code=banana::readProductCode(file,&title);
        return homebrewCode(code,title);
    }
    void run(string op) {
        if (busy()) return;
        notice.clear(); reason.clear(); reply.clear(); percent=-1;
        job=op;
        if(!helper) {notice="error";reason="helper";return;}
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
        if(page==6)args[8]=std::to_string(bytes);
        if(page==7) {
            args[6]=std::to_string(offset);
            if(op!="trash-list") {
                args[4]=std::to_string(trashed[row].card);
                args[5]=trashed[row].id;
            }
        }
        if(cheatList()) {
            args[6]=std::to_string(offset+row);
            args[8]=cheatHash;
            if(op=="cheat-add") {
                args[6]=std::to_string(cheatTotal);
                args[7]=entry.label()+":"+entry.code;
            }
            if(op=="cheat-open" || op.rfind("db",0)==0) {
                bool open=op=="cheat-open" || op=="dbkeys";
                args[5]=op=="cheat-open"?(dbPresent?tabChoice:"my"):op=="dbcheat-toggle" || op=="dbcheat-ack"?dbRows[row].id:"-";
                args[6]=std::to_string(open?0:op=="dbcheat-toggle"?offset+row:offset);
                args[7]=open?"-":dbFilter();
                args[8]=open || op=="dbcheats"?"-":dbHash;
            }
        }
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
        if(cmd=="face" && job=="mii-status"){
            string state;
            if(in>>state && (state=="ready" || state=="missing" || state=="invalid"))notice=state;
            else notice="error";
            return;
        }
        if(cmd=="mii" && job=="mii-import"){notice="mii";return;}
        if(cmd=="contents" && page==4 && job=="contents"){readContent(in);return;}
        if(cmd=="trash" && page==7 && job=="trash-list"){readTrash(in);return;}
        if(cmd=="trashed" && page==6){removed=true;return;}
        if((cmd=="restored" || cmd=="erased") && page==7) {
            if(cmd=="restored")restoredKey=peel::profile(trashed[row].source()).stem().string();
            trashNotice=cmd;
            run("trash-list");return;
        }
        if(cmd=="open" && cheatList() && job=="cheat-open") {readOpen(in);ackSelected();return;}
        if(cmd=="dbcheats" && cheatList()) {readDb(in);ackSelected();return;}
        if(cmd=="keys" && cheatList() && job=="dbkeys") {
            string chars;
            if(!(in>>chars)) {notice="error";return;}
            dbSearch=TitleSearch(chars=="-"?string():chars);
            dbKeys=dbSearching=true;draft=dbQuery;
            return;
        }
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
        if(page==0 && package && helper) {gate.clear();run("inspect");}
        if(page==0 && gameSave()) run("titles");
    }
    void show(const Item* item,const slot_set& slots,int initial=0,const string& tab="-") {
        *this=LibraryTools{};
        open=true;tabChoice=tab;
        if(initial==4){page=4;run("contents");return;}
        if(initial==8){page=8;console.read();return;}
        if(initial==7){page=7;run("trash-list");return;}
        if(!item) {selectPage(2);return;}
        package=packageFile(*item);
#ifdef PEEL_GAME_FOLDERS
        ownFolder=GameFolders::own(item->source);
#endif
        builtIn=item->builtIn;
        file=item->file;
        std::error_code ec;
        auto size=fs::file_size(file,ec);
        if(!ec) bytes=size;
        if(!package) {
            uint64_t title=0;
            auto code=banana::readProductCode(file,&title);
            if(title) {
                char hex[17];snprintf(hex,sizeof hex,"%016llX",(unsigned long long)title);id=hex;
            }
            regionMask=banana::readRegionMask(file);
            std::error_code ec;
            errMarker=id.size()==16 && fs::exists(peel::cheats::stateDir/(id+".err"),ec);
            homebrew=!strcasecmp(file.extension().c_str(),".3dsx") || homebrewCode(code,title);
            release=homebrew?"":releaseRegion(code,id);
            key=fs::path(slots.item[0].path).stem().string();
            if (!gameSave()) slot=slots.latest<0?1:slots.latest+1;
        }
        if(initial==3 && canCheat()) openCheats();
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
        if(!peel::unchanged(p.path,p.game) || !peel::save(p.path,next)) return false;
        p.game=std::move(next); return true;
    }
    void press(Key k,peel::Preferences& prefs) {
        if(busy()) return;
        adoptedNote=false;
        if(showingReport()) {
            if(k==Key::B || k==Key::MENU || k==Key::A) closeReport();
            return;
        }
        ++revision;
        if(cal.active) {cal.press(k,notice);return;}
        if(dbSearching) {searchPress(k);return;}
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
        if(page==8){consolePress(k);return;}
        if(page>=6){trashPress(k);return;}
        if(cheatList()) {cheatPress(k,prefs);return;}
        if(page==0 && row==2 && canCheat() && k==Key::A) {openCheats();return;}
        if(page==0 && k==Key::A && row==trashRow()) {armed=true;notice.clear();reason.clear();page=6;return;}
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
        if(page==2 && deviceRow()==3) {notice.clear();cal.start();return;}
        if(page==2 && deviceRow()==0) {run("export");return;}
        if(page==0 && package && gate!="ready") return;
        if(page==1 && (row==2?(backup.empty() || backup=="-"):!present)) return;
        if(!armed) {armed=true;notice.clear();return;}
        armed=false;
        if(page==1) {run(row==1?"backup":row==2?"restore":"remove");return;}
        if(page==2 && deviceRow()==2) {run("opendsp");return;}
        if(page==2) {restart=true;return;}
        if(package) {run("install");return;}
        if(row==0) notice=profile(prefs)?"ok":"error";
        else {
            auto copy=prefs.game;
            copy["peel_right_stick"]=prefs.index(peel::stickRow,true)==2?"c_stick_and_touchscreen":"c_stick";
            if(peel::unchanged(prefs.path,prefs.game) && peel::save(prefs.path,copy)) {prefs.game=std::move(copy);notice="ok";}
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
        if(dbSearching) {++revision;searchTap(x,y);return;}
        if(cheatList() && dbPresent && y>=14 && y<70) {
            // Side boxes page, the two halves pick a tab.
            if(x<96) press(Key::LEFT,p);
            else if(x>=544) press(Key::RIGHT,p);
            else if(x>=100 && x<540 && (x>=320)!=dbTab) {++revision;showTab(x>=320);}
            return;
        }
        if(dbList() && y>=88 && y<416 && !p.builtinCheats()) {
            if(y>=104 && y<294) press(Key::START,p);
            return;
        }
        if(dbList() && y>=360 && y<404) {
            // The filter line cycles the category. Its right end (the x mark) clears the filter.
            if(x>=540 && filtered() && dbUsable() && dbVer!="-") {++revision;disarm();clearFilter();}
            else press(Key::SELECT,p);
            return;
        }
        if(page==8) {consoleTap(x,y,p);return;}
        if(page>=6) {trashTap(x,y,p);return;}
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
            if((page==1 || page==5 || (page==0 && !package)) && x>=209 && x<369)press(Key::X,p);
            if(x>=375) press(Key::A,p);
        } else if(y>=88 && y<88+count()*62 && (y-88)%62<54) {
            int target=(y-88)/62;
            if(cheatList() && (dbTab?!dbUsable():notice=="error")) return;
            if(target!=row) {armed=false;notice.clear();}
            row=target;
            press((page==1 || page==5) && !row && x<320?Key::LEFT:Key::A,p);
        }
    }
};
