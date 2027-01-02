#pragma once
#include "include/peel_paths.h"
#include "search.h"
#include "updates.h"
#include "state/slots.h"
#include "library-tools.h"
#include "mii-country.h"
#include "font-library.h"
#include "session-tools.h"
#include "install-index.h"
#include "play-card/controls.h"
#include "play-card/learning-panel.h"
// Navigation and touch actions share one model. The shelves are indexes
// into the same list, so changing a filter never changes a game's profile.
#include "button-view.h"
#include "play-card/vulkan-prompt.h"
#include "play-card/keyboard.h"
static uint16_t physicalButton(Key k) {
    switch(k) {
        case Key::B:return 1; case Key::Y:return 2;
        case Key::SELECT:return 4;case Key::START:return 8;
        case Key::UP:return 16;case Key::DOWN:return 32;
        case Key::LEFT:return 64;case Key::RIGHT:return 128;
        case Key::A:return 256;case Key::X:return 512;
        case Key::L:return 1024;case Key::R:return 2048;
        default:return 0;
    }
}
struct Catalog {
    peel::ButtonEditor mapping;
    bool mapFocus=false,renaming=false,namesChanged=false;
    int typing=0; // what the keyboard edits: 0 game title, 1 console name, 2 Play Coins, 3 default Mii, 4 subregion
    void startTyping() {
        if(!tools.typing)return;
        typing=tools.typing;tools.typing=0;
        auto lang=language(prefs.interfaceLanguage()).lang;
        if(typing==1)keyboard_text_start(lang,peel::ConsoleInfo::nameLimit,0);
        else keyboard_text_start(lang,3,1);
        renaming=true;
    }
    void renameEvent(uint16_t down,int x=-1,int y=-1){
        keyboard_input(down,x,y);
        if(keyboard_pending())return;
        renaming=false;
        const char* name=nullptr;
        int button=keyboard_name_result(&name);
        const int target=typing;
        typing=0;
        if(target)++tools.revision;
        if(button<1)return;
        if(target==4){
            if(name && *name && strspn(name,"0123456789")==strlen(name) && atoi(name)<=255)mi.region=atoi(name);
            else mi.status="range";
            return;
        }
        if(target==3){prefs.nameMii(button==1?"":name);mi.status=prefs.failed?"error":"saved";return;}
        if(target==1){tools.consoleDone(tools.console.setName(name,button==1));return;}
        if(target==2){tools.consoleDone(tools.console.setCoins(std::min(atoi(name),peel::ConsoleInfo::coinLimit)));return;}
        namesChanged=peel::saveName(keys[index()],name,button==1);
        if(!namesChanged)session.notice=-1;
    }
    int columns=4;  // the view shows more on a wide upper panel
    int shelfRows=2; // and higher
    bool onlyTouch=false; // no buttons: "Back" is not on the shelf then, and must not leave Peel unseen
    int page() const {return shelfRows*columns;}
    const vector<Item>& games;
    static constexpr int homebrews=3, installs=4, tabs=5, rows=5;
    int playable=0, packages=0;
    bool builtIn() const {return !empty() && games[index()].builtIn;}
    bool installing() const {return tab==installs;}
    std::array<InstallInfo,rows> details{};
    int loadedPage=-1;
    void loadPage() {
        int start=cursor/rows*rows;
        if(!installing() || start==loadedPage)return;
        loadedPage=start;
        for(int i=0;i<rows && start+i<int(visible.size());++i)
            details[i]=InstallInfo::read(games[visible[start+i]].file);
    }
    Updates updates;
    LibraryTools tools;
    bool package() const {return !empty() && packageFile(games[index()]);}
    bool hub=false,calFocus=false,returnHub=false,fromCal=false;
    string cheatTab="-";  // last cheat page tab, "my" or "db". LibraryTools is reset on show().
    // Visual order is also the D-pad order. Only the lower row needs a game.
    struct Hub {
        enum { Installer, Diagnostics, Console, Details, Cheats, Saves, Count };
        static constexpr int cols=3, left=22, pitch=202, width=192;
        static constexpr int top=106, step=176, height=122;
        static constexpr int modsX=350, modsY=top+step-44;
        static bool needsGame(int id) { return id>=Details; }
        // Without the helper these tiles would only fail. The others close the gaps of their row.
        static constexpr bool has(int id) { return LibraryTools::helper || (id!=Installer && id!=Cheats && id!=Saves); }
        static constexpr int place(int id) {
            if(LibraryTools::helper)return id;
            int at=id/cols*cols;
            for(int i=at;i<id;++i)at+=has(i);
            return at;
        }
        static int next(int id,Key k) {
            const int step=k==Key::LEFT?-1:k==Key::RIGHT?1:cols;
            id=(id+Count+step)%Count;
            while(!has(id))id=step==cols?id/cols*cols+(id+1)%cols:(id+Count+step)%Count;
            return id;
        }
        static int hit(int x,int y) {
            x-=left; y-=top;
            if(x<0 || y<0 || x>=pitch*cols || y>=step*2 || x%pitch>=width || y%step>=height)return -1;
            const int at=y/step*cols+x/pitch;
            if(LibraryTools::helper)return at;
            for(int i=0;i<Count;++i)if(has(i) && place(i)==at)return i;
            return -1;
        }
    };
    int tile=LibraryTools::helper?Hub::Installer:Hub::Diagnostics;
    struct ModList {
        static constexpr int rows=5,top=90,step=63;
        vector<string> names;
        int cursor=0;
        bool active=false,failed=false;
        string root,initial;
        bool header=false,rom=false,code=false,plugin=false;
        int first() const {return cursor/rows*rows;}
        void focus(int index) {
            using namespace peel::graphics;
            cursor=index;
            const auto& name=names[cursor];
            failed=header=rom=code=false;
            if(plugin || name==".off")return;
            fs::path dir=root;
            if(name!=".default")dir=dir/"peel"/name;
            header=Regular(dir/"exheader.bin");
            rom=Folder(dir/"romfs") || Folder(dir/"romfs_ext");
            code=Regular(dir/"code.ips") || Regular(dir/"code.bps") ||
                (Folder(dir/"exefs") && (Regular(dir/"exefs/code.ips") || Regular(dir/"exefs/code.bps")));
        }
    } mods;
    void openMods() {
        auto& g=prefs.shared;
        if(empty() || package() || g.root.empty())return;
        vector<string> names;
        if(!peel::graphics::Profiles(g.root,names)){
            prefs.failed=true;
            if(mods.active)mods.failed=true;
            return;
        }
        mods.names.swap(names);
        mods.plugin=false;
        mods.initial=g.profile=peel::graphics::Read(g.root);
        g.checkHeaders();
        mods.root=g.root;
        mods.active=true;
        prefs.failed=false;
        auto it=std::find(mods.names.begin(),mods.names.end(),g.profile);
        if(it==mods.names.end()){mods.active=false;prefs.failed=true;return;}
        mods.focus(int(it-mods.names.begin()));
    }
    void modKey(Key k) {
        auto& g=prefs.shared;
        if(k==Key::X) {
            if(mods.plugin){openMods();return;}
            auto dir=peel::plugin::directory(prefs);
            if(dir.empty()){mods.failed=true;return;}
            mods.plugin=true;mods.root=dir.string();mods.names=peel::plugin::scan(dir);
            mods.initial=peel::plugin::selected(prefs);
            auto it=std::find(mods.names.begin(),mods.names.end(),mods.initial);
            mods.focus(it==mods.names.end()?0:int(it-mods.names.begin()));return;
        }
        int n=int(mods.names.size());
        if(k==Key::B || k==Key::SELECT) {mods.active=false;return;}
        if(k==Key::UP || k==Key::DOWN) mods.focus((mods.cursor+n+(k==Key::UP?-1:1))%n);
        if(k==Key::LEFT || k==Key::RIGHT || k==Key::L || k==Key::R) {
            int pages=(n+ModList::rows-1)/ModList::rows;
            if(pages>1)mods.focus(((mods.cursor/ModList::rows+pages+
                (k==Key::LEFT || k==Key::L?-1:1))%pages)*ModList::rows);
        }
        if(k!=Key::A)return;
        const auto& name=mods.names[mods.cursor];
        if(mods.plugin) {
            auto next=prefs.game;
            if(name==".off")next.erase(peel::plugin::key);
            else if(peel::plugin::directory(prefs)!=mods.root || !peel::plugin::safe(mods.root,name)) {
                mods.failed=true;return;
            }else next[peel::plugin::key]=name;
            mods.failed=!SessionTools::write(prefs,next);
            mods.active=mods.failed;
            return;
        }
        if(g.root!=mods.root || peel::graphics::Read(g.root)!=mods.initial ||
            (name!=mods.initial && !peel::graphics::Save(g.root,name))) {
            mods.failed=true;
            return;
        }
        g.profile=name;
        g.checkHeaders();
        mods.active=false;
    }
    StickWizard preview;
    peel::GameFonts fonts;
    int appRow=0; // Additional System rows depend on the active scope.
    void appChange(int step) {
        if(prefs.isMii(appRow)){prefs.changeMii(step);return;}
        if(prefs.local){fonts.change(prefs,step);return;}
        if(prefs.changeApp(appRow,step) && appRow==peel::AppOrder)orderShelf();
    }
    int settingAction=DISPLAY_NONE;
    vulkan_prompt vulkan{};
    void adjustSetting(int step) {
        if(prefs.row==peel::rendererRow && prefs.asksVulkan(step)) vulkan={1,step};
        else prefs.change(step);
    }
    void answerVulkan(int answer) {
        if(!answer)return;
        vulkan.open=0;
        if(answer>0)prefs.change(vulkan.step);
    }
    bool returnSettings=false, returnLocal=false;
    int settingsLine() const {
        if(!settingAction)return prefs.position();
        return prefs.visibleCount(prefs.section())+(settingAction==DISPLAY_ADVICE);
    }
    void focusSystem(int line) {
        const int n=prefs.visibleCount(DISPLAY_SYSTEM);
        appRow=std::max(0,line-n+1);
        prefs.row=prefs.first(DISPLAY_SYSTEM)+std::min(n-1,line);
    }
    void focusLine(int group,int line) {
        settingAction=display_action(group,line);
        prefs.row=prefs.rowAt(group,settingAction?0:line);
    }
    void openSettingAction() {
        if(settingAction==DISPLAY_MORE){changePage(DISPLAY_DETAIL);return;}
        if(empty() || package())return;
        returnSettings=true;returnLocal=prefs.local;
        editing=false;cardOpen=true;
        lab.start(prefs,games[index()].file);
        lab.go(settingAction==DISPLAY_ADVICE?2:3,prefs);
    }
    void afterLab() {
        launch=!lab.trialChange.empty();
        if(!lab.open && returnSettings && !launch) {
            returnSettings=cardOpen=false;editing=true;
            prefs.row=0;prefs.local=returnLocal;
        }
    }
    int settingsPage() const {return hub?DISPLAY_MANAGE:prefs.section();}
    void changeSettingsTab(int tab) {
        changePage(peel::settingsGroup((tab+DISPLAY_TABS)%DISPLAY_TABS));
    }
    void changePage(int group) {
        if(!display_page(group) && group!=DISPLAY_MANAGE && group!=DISPLAY_SYSTEM && group!=DISPLAY_INPUT)return;
        settingAction=DISPLAY_NONE;appRow=0;hub=group==DISPLAY_MANAGE;
        mapFocus=false;calFocus=group==3;
        if(!hub)prefs.row=prefs.first(group);
        if(group==2 && prefs.local)fonts.scan();
    }
    void openTile() {
        if(tile==Hub::Installer) {
            editing=hub=false;query.clear();filter(installs);return;
        }
        if(empty() && Hub::needsGame(tile))return;
        editing=false;returnHub=true;
        if(!Hub::needsGame(tile))tools.show(nullptr,slots,tile==Hub::Console?8:0);
        else tools.show(&games[index()],slots,tile==Hub::Cheats?3:tile==Hub::Saves?1:0,cheatTab);
        tools.builtinOn=prefs.builtinCheats();
    }
    void manage() {
        if(!LibraryTools::helper && package())return; // the list says why
        editing=false;
        tools.show(empty()?nullptr:&games[index()],slots,0,cheatTab);
        tools.builtinOn=prefs.builtinCheats();
    }
    slot_set slots{};
    int resume=-1;
    // Keep only tiny, downsampled tiles while browsing manual saves.
    std::array<rnds::Bitmap,SLOT_COUNT> tiles{};
    int currentQuickMode(slot_info& q) const {
        return !empty() && !package() && SessionTools::enabled(prefs) ?
            SessionTools::latest(q,slots,prefs,false):-1;
    }
    static rnds::Bitmap previewImage(const slot_picture& pic) {
        rnds::Bitmap b;b.w=SLOT_W;b.h=SLOT_H;b.px.resize(SLOT_W*SLOT_H*4);
        for(int i=0;i<SLOT_W*SLOT_H;++i){
            uint32_t c=pic.pixels[i];
            b.px[i*4]=c>>16;b.px[i*4+1]=c>>8;b.px[i*4+2]=c;b.px[i*4+3]=255;
        }
        return b;
    }
    bool welcome=false, credits=false;
    int guidePage=0;
    static constexpr int guidePages=3;
    void guideKey(Key k) {
        int d=(k==Key::R || k==Key::RIGHT)-(k==Key::L || k==Key::LEFT);
        if(d)guidePage=(guidePage+guidePages+d)%guidePages;
        else if(k==Key::A || k==Key::B || k==Key::START || k==Key::MENU)closeWelcome();
    }
    long long lastFPS=-1,lastSpeed=-1;
    unsigned long long sessions=0;
    std::string played, lastPlayed;
    bool hasSlots() const { return !empty() && !package() && slots.latest>=0; }
    void showResume() {
        resume=slots.latest;
        tiles={};
        slot_picture pic{};
        for(int i=0;i<SLOT_COUNT;++i)
            if(slot_picture_read(&slots.item[i],&pic))tiles[i]=rnds::resize(previewImage(pic),100,60);
        if (resume>=0) fprintf(stderr,"Resume picker slot=%d\n",resume+1);
    }
    string notesKey() const {return "notes."+updates.current;}
    // A missing end marker can also mean power loss. Offer a local report once,
    // without guessing why the previous session stopped or submitting anything.
    void interruptedRun(const fs::path& path=PEEL_DATA_ROOT "/last.log") {
#ifdef PEEL_NO_DIAGNOSTICS
        (void)path;
        return;
#endif
        if(!prefs.diagnostics() || welcome || updates.reading() || tools.open)return;
        struct stat st{};
        if(lstat(path.c_str(),&st) || !S_ISREG(st.st_mode) || st.st_size<=0)return;
        string token=std::to_string(st.st_mtim.tv_sec)+"."+std::to_string(st.st_size);
        auto seen=history.find("interruption.seen");
        if(seen!=history.end() && seen->second==token)return;
        std::ifstream in(path,std::ios::binary);
        if(!in)return;
        in.seekg(std::max<off_t>(0,st.st_size-8192));
        char data[8192];
        in.read(data,sizeof data);
        string tail(data,in.gcount());
        if(tail.find("[launcher] exit=")!=string::npos || tail.find("clean exit")!=string::npos ||
           tail.find("[peel ")==string::npos)return;
        tools.show(nullptr,slots);
        tools.interrupted=true;
        history["interruption.seen"]=token;
        if(!saveHistory(history))failed=true;
    }
    void showNewVersion() {
        if (!welcome && updates.canRead() && !history.count(notesKey())) updates.readInstalled();
    }
    void notesKeyPress(Key k) {
        auto& u=updates;
        if (k==Key::A || k==Key::B || k==Key::MENU || k==Key::START) {
            if (u.notesPage==Updates::Installed && !history.count(notesKey())) {
                history[notesKey()]="1";
                if (!saveHistory(history)) failed=true;
            }
            u.notesPage=Updates::Closed;
        } else (u.notesPage==Updates::Installed?u.localNotes:u.remoteNotes).move(k);
    }
    void closeWelcome() {
        welcome=false;
        guidePage=0;
        if(credits)return;
        history["welcome.015"]="1";
        showNewVersion();
        if (!saveHistory(history)) failed=true;
    }
    void resumeKey(Key k) {
        if (k==Key::B || k==Key::MENU) {resume=-1;tiles={};}
        else if (k==Key::LEFT || k==Key::RIGHT)
            resume=(resume+(k==Key::LEFT?SLOT_COUNT-1:1))%SLOT_COUNT;
        else if (k==Key::A && slots.item[resume].bytes) {
            slot_picture pic{};
            session.restoreMode=slot_picture_read(&slots.item[resume],&pic)?int(pic.mode):-1;
            launch=true;
        }
    }
    TitleSearch search;
    bool searching=false;
    string query, savedQuery;
    int savedCursor=0;
    peel::Preferences prefs;
    peel::lab::Controls lab;
    const fs::path state=PEEL_DATA_ROOT "/library.conf";
    bool historyReadable=true;
    peel::Values history;
    bool saveHistory(const peel::Values& values) const {
        return historyReadable && peel::save(state,values);
    }
    vector<string> keys;
    vector<int> visible;
    int tab=0, cursor=0;
    bool cardOpen=false, editing=false, failed=false, launch=false, back=false;
    explicit Catalog(const vector<Item>& items, peel::Preferences settings={}) : games(items), search(items), prefs(std::move(settings)),
            history(peel::loadOptional(state,&historyReadable)) {
        failed=!historyReadable;
        for (auto& game:games) keys.push_back(peel::profile(game.source).stem().string());
        for(const auto& game:games) {
            if(packageFile(game)) ++packages;
            else if(!game.builtIn) ++playable;
        }
        filter(!playable && packages?installs:0);
    }
    bool empty() const { return visible.empty(); }
    int index() const { return empty() ? -1 : visible[cursor]; }
    bool star(int i) const { return i>=0 && !games[i].builtIn && history.count("fav."+keys[i]); }
    uint64_t number(const string& key) const {
        auto it=history.find(key);
        return it==history.end()?0:strtoull(it->second.c_str(),nullptr,10);
    }
    uint64_t recent(int i) const { return number("run."+keys[i]); }
    void select(int i) {
        cursor=empty()?0:std::clamp(i,0,int(visible.size())-1);
        if (installing()) loadPage();
        else if (!empty()) prefs.open(games[index()].source);
        else prefs.open("probe.3dsx");
        slots={}; slots.latest=-1; resume=-1; played.clear(); lastPlayed.clear(); lastFPS=lastSpeed=-1;sessions=0;
        if (!empty() && !package()) {
            slot_scan(&slots,games[index()].file.c_str());
            auto path=prefs.path;
            card_record rec{};
            if (card_read(path.replace_extension(".play").c_str(),&rec)) {
                char buf[40];
                card_time(buf,sizeof buf,rec.seconds);
                played=buf;
                struct stat st{};
                struct tm local{};
                if (!stat(path.c_str(),&st) && localtime_r(&st.st_mtime,&local)) {
                    strftime(buf,sizeof buf,"%m/%d %H:%M",&local);
                    lastPlayed=buf;
                }
                sessions=rec.sessions;
                auto report=peel::loadOptional(peel::lab::file(prefs.path));
                lastFPS=peel::lab::number(report,"run.fps");
                if(peel::lab::number(report,"run.clean")==1)
                    lastSpeed=peel::lab::number(report,"run.speed");
            }
        }
    }
    vector<uint64_t> durations;
    void orderShelf() {
        if(installing() || empty())return;
        const int selected=index();
        auto order=tab==1?peel::LibraryOrder::Recent:prefs.order();
        if(order==peel::LibraryOrder::Time && durations.empty()){
            // The library process exits on launch. Read at most once per game per process.
            durations.resize(games.size());
            for(size_t i=0;i<games.size();++i)if(!packageFile(games[i])){
                card_record rec{};
                auto f=peel::profile(games[i].source);
                if(card_read(f.replace_extension(".play").c_str(),&rec))durations[i]=rec.seconds;
            }
        }
        auto score=[&](int i)->uint64_t{
            if(order==peel::LibraryOrder::Time)return durations[i];
            return order==peel::LibraryOrder::Recent?recent(i):0;
        };
        // Indexes refer to the original, name-sorted library, including aliases.
        std::sort(visible.begin(),visible.end(),[&](int a,int b){
            auto x=score(a),y=score(b);return x==y?a<b:x>y;
        });
        cursor=int(std::find(visible.begin(),visible.end(),selected)-visible.begin());
    }
    // Headers are read the first time the Homebrew tab opens, once per process.
    vector<bool> homebrew;
    void readKinds() {
        if(!homebrew.empty() || games.empty())return;
        homebrew.reserve(games.size());
        for(const auto& game:games)homebrew.push_back(!packageFile(game) && LibraryTools::homebrewFile(game.file));
    }
    // One column of the touch tab bar.
    static constexpr int tabLeft=90, tabStep=92;
    // Where CIA files cannot be installed, the last tab is there only to say so about those on the card.
    int tabCount() const {return LibraryTools::helper || packages?tabs:tabs-1;}
    int tabX() const {return tabLeft+(tabs-tabCount())*tabStep/2;}
    void filter(int value) {
        int previous=index();
        tab=(value+tabCount())%tabCount();
        if(tab==homebrews) readKinds();
        loadedPage=-1;
        if(installing()) query.clear();
        visible.clear();
        auto needle=TitleSearch::normalize(query);
        for (int i=0;i<int(games.size());++i)
            if (installing()?packageFile(games[i]):
                !packageFile(games[i]) && (tab==homebrews ? homebrew[i] :
                    !games[i].builtIn && (tab==0 || (tab==1 && recent(i)) || (tab==2 && star(i)))) &&
                search.match(i,needle)) visible.push_back(i);
        cursor=0;orderShelf();
        auto pos=std::find(visible.begin(),visible.end(),previous);
        select(pos==visible.end()?0:int(pos-visible.begin()));
    }
    void restore(int shelf,const string& id,const string& text) {
        if (shelf<0 || shelf>installs) return;
        query=text;
        filter(shelf);
        auto it=std::find_if(visible.begin(),visible.end(),[&](int i){return keys[i]==id;});
        if (it!=visible.end()) select(int(it-visible.begin()));
        else { query.clear(); filter(0); }
    }
    void searchKey(Key k) {
        auto letters=rnds::utf8to32(query);
        switch(k) {
            case Key::A: if(letters.size()<32) letters+=search.alphabet[search.cursor]; break;
            case Key::X: if(!letters.empty()) letters.pop_back(); break;
            case Key::Y: letters.clear(); break;
            case Key::B:
                query=savedQuery; filter(tab); select(savedCursor); searching=false; return;
            case Key::SELECT: case Key::START:
                if (!empty() || query.empty()) searching=false;
                return;
            default: search.move(k); return;
        }
        query=TitleSearch::utf8(letters);
        filter(tab);
    }
    void favorite() {
        if (empty() || installing() || builtIn()) return;
        auto next=history;
        auto key="fav."+keys[index()];
        if (!next.erase(key)) next[key]="1";
        failed=!saveHistory(next);
        if (!failed) {
            history.swap(next);
            if (tab==2) { filter(tab); if(empty()) { query.clear(); filter(tab); } }
        }
    }
    void markLaunch() {
        if (empty() || installing() || builtIn()) return;
        auto id=std::to_string(number("counter")+1);
        history["counter"]=id;
        history["run."+keys[index()]]=id;
        if (!saveHistory(history)) failed=true;
    }
    string returnKey;  // selected after a reload, empty for the current game
    string reloadKey() const {return !returnKey.empty()?returnKey:empty()?string():keys[index()];}
    // The game list is fixed while the library runs. Reload it after a file moved.
    void toolsDone() {
        if(mi.page==MiiMenu::Import && !tools.busy()){
            if(tools.job=="mii-status"){
                mi.face=tools.notice;
                tools.notice.clear(); // A read-only check should not play the saved cue.
            }else if(tools.job=="mii-import"){
                if(tools.notice=="mii"){mi.face="ready";mi.home();mi.status="imported";}
                else mi.status=tools.reason.empty()?"error":tools.reason;
            }
            return;
        }
        if(!tools.removed)return;
        const int n=int(visible.size());
        returnKey=n>1?keys[visible[cursor+1<n?cursor+1:cursor-1]]:"-";
        tools.open=false;namesChanged=true;
    }
    void returnFromTools() {
        startTyping();
        if(!tools.open && !tools.restoredKey.empty()) {returnKey=tools.restoredKey;namesChanged=true;}
        // LibraryTools records the tab at page entry and on every switch, even while its list loads.
        if(tools.dbPresent && tools.tabChoice!="-") cheatTab=tools.tabChoice;
        if(!tools.open && returnHub){editing=true;returnHub=false;}
        if(fromCal && !tools.cal.active && tools.notice.empty()) {
            tools.open=false;editing=true;fromCal=false;
        } else if(fromCal && !tools.open) {editing=true;fromCal=false;}
    }
    peel::learning::Panel learning;
    void showLearning() {
        learning.start(prefs,empty() || package()?fs::path{}:games[index()].file);
    }
    void learningInput(Key k,int x=-1,int y=-1) {
        if(x<0)learning.key(prefs,k);else learning.tap(prefs,x,y);
        if(!learning.open && lab.open) {
            lab.start(prefs,games[index()].file);
            lab.go(2,prefs);
        }
    }
    #include "session-actions.h"
    #include "mii-menu.h"
    void key(Key k) {
        if(vulkan.open) {
            answerVulkan(k==Key::MENU?-1:vulkan_answer(physicalButton(k),-1,-1));
            return;
        }
        if(renaming){renameEvent(k==Key::MENU?4:physicalButton(k));return;}
        if(mi.page){miiKey(k);return;}
        if(mapping.open){mapping.event(prefs,physicalButton(k));return;}
        if(learning.open){learningInput(k);return;}
        if(session.page){sessionKey(k);return;}
        if (updates.reading()) {notesKeyPress(k);return;}
        if (welcome) {guideKey(k);return;}
        if (credits) {
            if(k==Key::X){guidePage=0;welcome=true;return;}
            if (k==Key::B || k==Key::SELECT || k==Key::MENU) credits=false;
            return;
        }
        if (tools.open) {tools.press(k,prefs);returnFromTools();return;}
        if (!welcome && !updates.open && !editing && !searching && !lab.open && resume<0 &&
            ((cardOpen && k==Key::UP) || (empty() && !installing() && k==Key::MENU) ||
             (package() && (k==Key::A || k==Key::START || k==Key::MENU)))) {
            manage(); return;
        }
        if (resume>=0) { resumeKey(k); return; }
        if (!editing && !updates.open && !searching && !lab.open && k==Key::START && hasSlots()) {
            showResume(); return;
        }
        if (updates.open) { updates.key(k); return; }
        if (launch || back) return;
        if (cardOpen) {
            if(lab.open && lab.page==2 && !lab.confirm && k==Key::START){showLearning();return;}
            if (lab.open) { lab.key(prefs,k); afterLab(); return; }
            if(k==Key::DOWN && !empty() && !package()){session.show(SessionTools::Desk);return;}
            if (k==Key::X || k==Key::Y || k==Key::SELECT) {
                lab.start(prefs,games[index()].file);
                lab.go(k==Key::Y?2:k==Key::SELECT?3:0,prefs);
                return;
            }
            const int n=int(visible.size());
            if (k==Key::B || k==Key::MENU) cardOpen=false;
            else if (k==Key::A || k==Key::START) askLaunch();
            else if (k==Key::L || k==Key::LEFT) select((cursor+n-1)%n);
            else if (k==Key::R || k==Key::RIGHT) select((cursor+1)%n);
            return;
        }
        if (searching) { searchKey(k); return; }
        if (editing) {
            if(mods.active){modKey(k);return;}
            if((hub && k==Key::Y) || (!hub && prefs.row==peel::modRow && k==Key::SELECT)) {
                openMods();return;
            }
            if(k==Key::L || k==Key::R){changeSettingsTab(peel::settingsTab(settingsPage())+(k==Key::L?-1:1));return;}
            int rendererSection=display_renderer_section(settingsPage());
            if(rendererSection>0 && k==Key::B) {
                changePage(DISPLAY_RENDERER);settingAction=DISPLAY_MORE;return;
            }
            if(display_has_pager(rendererSection) && k==Key::SELECT) {
                changePage(DISPLAY_DETAIL+display_advanced_step(rendererSection,1)-1);return;
            }
            if(settingAction && k!=Key::UP && k!=Key::DOWN) {
                if(k==Key::A || k==Key::RIGHT)openSettingAction();
                else if(k==Key::START && settingAction==DISPLAY_MORE)showLearning();
                else if(k==Key::B){editing=false;settingAction=DISPLAY_NONE;}
                return;
            }
            if(hub) {
                if(LibraryTools::helper && (k==Key::X || k==Key::SELECT)){editing=false;returnHub=true;tools.show(nullptr,slots,k==Key::X?4:7);return;}
                if(k==Key::B){editing=hub=false;return;}
                if(k==Key::A || k==Key::START)openTile();
                else if(k==Key::LEFT || k==Key::RIGHT || k==Key::DOWN || k==Key::UP)
                    tile=Hub::next(tile,k);
                return;
            }
            if (prefs.section()==3 && (k==Key::SELECT || (calFocus && k==Key::A))) {
                preview=StickWizard{};fromCal=true;
                editing=false;tools.show(nullptr,slots);tools.row=LibraryTools::stickRow;tools.cal.start();return;
            }
            if(prefs.section()==3 && mapFocus) {
                if(k==Key::A)mapping.start(prefs,empty()?string{}:games[index()].title);
                else if(k==Key::Y && !empty())prefs.toggleScope();
                else if(k==Key::UP || k==Key::DOWN){
                    mapFocus=false;calFocus=k==Key::UP;prefs.row=peel::stickRow;
                }else if(k==Key::B)editing=false;
                else if(k==Key::START)manage();
                return;
            }
            if(prefs.section()==3 && calFocus) {
                if(k==Key::Y && !empty()){
                    calFocus=false;mapFocus=true;prefs.toggleScope();
                }else if(k==Key::DOWN || k==Key::UP) {
                    calFocus=false;mapFocus=k==Key::DOWN;
                    prefs.row=k==Key::DOWN?peel::stickRow:peel::graphicsRow-1;
                } else if(k==Key::B)editing=false;
                else if(k==Key::START)manage();
                return;
            }
            if(k==Key::UP || k==Key::DOWN) {
                int group=prefs.section();
                if(display_page(group)) {
                    int count=prefs.visibleCount(group)+display_action_count(group);
                    int pos=settingsLine()+(k==Key::UP?-1:1);
                    if(rendererSection>0 && (pos<0 || pos==count)) {
                        group=DISPLAY_DETAIL+display_advanced_step(rendererSection,pos<0?-1:1)-1;
                        pos=pos<0?prefs.visibleCount(group)-1:0;
                    } else pos=(pos+count)%count;
                    focusLine(group,pos);
                    return;
                }
                int first=prefs.first(group),end=peel::sections[group+1];
                if(group==2){
                    int count=prefs.systemRows();
                    focusSystem((prefs.position()+appRow+count+(k==Key::UP?-1:1))%count);
                }else if(group==3 && ((k==Key::UP && prefs.row==first)||(k==Key::DOWN && prefs.row==end-1)))
                    {calFocus=k==Key::DOWN;mapFocus=!calFocus;}
                else prefs.row=first+(prefs.row-first+(k==Key::UP?-1:1)+end-first)%(end-first);
                return;
            }
            if(appRow && (k==Key::LEFT || k==Key::RIGHT || k==Key::A || k==Key::X)){
                if(prefs.isMii(appRow) && k==Key::A){openMiis();return;}
                appChange(k==Key::LEFT?-1:k==Key::X?0:1);return;
            }
            if(k==Key::Y || k==Key::B)appRow=0;
            if (prefs.section()==2 && k==Key::SELECT) {credits=true;return;}
            switch (k) {
                case Key::START:
                    if (rendererSection>=0) showLearning();
                    else if (prefs.section()==2) updates.show();
                    else if (prefs.section()==3) manage();
                    else if (!empty() && prefs.section()==0 && package()) manage();
                    else if (!empty() && prefs.section()==0) {
                        editing=false; cardOpen=true; key(Key::SELECT);
                    }
                    break;
                case Key::LEFT: adjustSetting(-1); break;
                case Key::RIGHT: case Key::A: adjustSetting(1); break;
                case Key::X: adjustSetting(0); break;
                case Key::Y:
                    if (!empty()) prefs.toggleScope();
                    if(prefs.section()==2 && prefs.local)fonts.scan();
                    break;
                case Key::B: editing=false; break;
                default: break;
            }
            return;
        }
        int n=int(visible.size());
        if(installing()) {
            if(k==Key::B)filter(0);
            else if(k==Key::L || k==Key::R)filter(tab+(k==Key::L?-1:1));
            else if(n && (k==Key::UP || k==Key::DOWN))select((cursor+n+(k==Key::UP?-1:1))%n);
            else if(n && (k==Key::LEFT || k==Key::RIGHT)) {
                int pages=(n+rows-1)/rows;
                select(((cursor/rows+pages+(k==Key::LEFT?-1:1))%pages)*rows);
            }
            return;
        }
        switch (k) {
            case Key::L: query.clear(); filter(tab-1); break;
            case Key::R: query.clear(); filter(tab+1); break;
            case Key::LEFT: if(n) select((cursor+n-1)%n); break;
            case Key::RIGHT: if(n) select((cursor+1)%n); break;
            case Key::UP: if(n) select(cursor>=columns ? cursor-columns :
                cursor+((n-1-cursor)/columns)*columns); break;
            case Key::DOWN: if(n) select(cursor+columns<n ? cursor+columns :
                ((cursor/columns+1)*columns<n ? n-1 : cursor%columns)); break;
            case Key::MENU: if (n) cardOpen=true; break;
            case Key::X: settingAction=DISPLAY_NONE;appRow=0;hub=calFocus=mapFocus=false; prefs.prepare(empty()?fs::path{}:games[index()].file); editing=true; break;
            case Key::SELECT:
                savedQuery=query; savedCursor=cursor; searching=true; search.cursor=0; break;
            case Key::Y: favorite(); break;
            case Key::A: case Key::START:
                if (empty()) {query.clear();filter(tab==0?homebrews:0);}
                else askLaunch();
                break;
            case Key::B:
                if (!query.empty()) { query.clear(); filter(tab); }
                else if (empty() && tab!=0) filter(0);
                else back=true;
                break;
            default: break;
        }
    }

    // Only the plain settings list has pages. Anything opened over it keeps its own L2 and R2.
    bool turnPage(int step) {
        if(!editing || hub || credits || updates.open || tools.open || mapping.open || vulkan.open || learning.open ||
           mods.active || session.page || mi.page || renaming || cardOpen || launch || back)return false;
        const int section=display_renderer_section(settingsPage());
        if(display_has_pager(section)) {
            changePage(DISPLAY_DETAIL+display_advanced_step(section,step)-1);
            return true;
        }
        if(!prefs.paged())return false;
        constexpr int size=peel::SettingsLayout::pageRows;
        const int pages=(prefs.systemRows()+size-1)/size;
        focusSystem((prefs.pageStart(appRow)/size+step+pages)%pages*size);
        return true;
    }
    // Coordinates in the same 640 × 480 design space as the drawing routines.
    // Keep the primary action on the right on both the shelf and play card.
    struct LaunchRow {
        static constexpr int left=22, end=618, gap=10, height=68;
        static constexpr int shelf=344, card=388, slots=182, play=389, single=238;
    };
    void tapLaunch(int x) {
        using R=LaunchRow;
        const bool saved=hasSlots();
        if(x<R::left || x>=R::end)return;
        if(x<(saved?R::slots:R::single)-R::gap)key(cardOpen?Key::B:Key::X);
        else if(x>=(saved?R::play:R::single))key(Key::A);
        else if(saved && x>=R::slots && x<R::play-R::gap)key(Key::START);
    }
    void tap(int x,int y) {
        if(vulkan.open) {answerVulkan(vulkan_answer(0,x,y));return;}
        if(renaming){renameEvent(0,x,y);return;}
        if(mi.page){miiTap(x,y);return;}
        if(mapping.open){mapping.event(prefs,0,x,y);return;}
        if(learning.open){learningInput(Key::A,x,y);return;}
        if(session.page){sessionTap(x,y);return;}
        if (updates.reading()) {
            auto& notes=updates.notesPage==Updates::Installed?updates.localNotes:updates.remoteNotes;
            if (y>=415 && y<466 && x>=22 && x<618) {
                if (x<154 || x>=456) key(Key::B);
                else if (notes.items.size()>ReleaseNotes::pageSize) {
                    if (x>=166 && x<299) key(Key::LEFT);
                    if (x>=311 && x<444) key(Key::RIGHT);
                }
            } else notes.tap(x,y);
            return;
        }
        if(welcome){
            if(x<22 || x>=618)return;
            if(y>=68 && y<116 && (x-22)%202<192)guidePage=(x-22)/202;
            if(y>=398 && y<458) {
                if(x<110)guideKey(Key::L);
                else if(x>=530)guideKey(Key::R);
                else if(x>=122 && x<518)guideKey(Key::A);
            }
            return;
        }
        if (credits) {
            if (y>=415 && y<472 && x>=22 && x<618) {
                if(x<240)key(Key::B);
                else if(x>=252)key(Key::X);
            }
            return;
        }
        if (tools.open) {tools.tap(x,y,prefs);returnFromTools();return;}
        if (resume>=0) {
            if (y>=385 && y<462) {
                if (x>=22 && x<220) key(Key::B);
                if (x>=238 && x<618) key(Key::A);
            } else if (y>=78 && y<210 && x>=22 && x<618 && (x-22)%120<115) resume=(x-22)/120;
            return;
        }
        if (updates.open) { updates.tap(x,y); return; }
        if (launch || back) return;
        if (cardOpen) {
            if(lab.open && lab.page==2 && !lab.confirm && !lab.details && !lab.saved && !lab.error &&
               x>=340 && x<620 && y>=365 && y<415){showLearning();return;}
            if (lab.open) { lab.tap(prefs,x,y); afterLab(); return; }
            if(y>=12 && y<64 && x>=325 && x<504){key(Key::DOWN);return;}
            if(y>=12 && y<64 && x>=184 && x<319) {manage();return;}
            if (y>=330 && y<379 && x>=22 && x<618) {
                if (x<218) key(Key::X);
                else if (x>=226 && x<408) key(Key::Y);
                else if (x>=416) key(Key::SELECT);
                return;
            }
            if (y>=LaunchRow::card && y<LaunchRow::card+LaunchRow::height) {
                tapLaunch(x);
            } else if (y>=12 && y<64 && x>=320 && x<618) key(x<470?Key::L:Key::R);
            return;
        }
        if (searching) {
            if (x<22 || x>=618) return;
            if (y>=18 && y<75 && x>460) key(Key::X);
            else if (y>=88 && y<136 && search.pages()>1) {
                if(x<108) key(Key::L); else if(x>=532) key(Key::R);
            } else if (y>=146 && y<378 && x>=25 && x<610) {
                int i=search.cursor/36*36+(y-146)/58*9+(x-25)/65;
                if(i<int(search.alphabet.size())) { search.cursor=i; key(Key::A); }
            } else if (y>=391 && y<456) key(x<188?Key::B:x<352?Key::Y:Key::START);
            return;
        }
        if (editing) {
            using S=peel::SettingsLayout;
            if(mods.active) {
                if(y>=424 && y<470) {
                    if(S::hit(x,22,190))key(Key::B);
                    else if(S::hit(x,218,204))key(Key::X);
                    else if(S::hit(x,428,190))key(Key::A);
                } else if(y>=ModList::top && y<ModList::top+ModList::step*ModList::rows &&
                    (y-ModList::top)%ModList::step<ModList::step-6 && S::hit(x,22,596)) {
                    int i=mods.first()+(y-ModList::top)/ModList::step;
                    if(i<int(mods.names.size()))mods.focus(i);
                } else if(y>=12 && y<79) {
                    if(x<105)key(Key::L);
                    else if(x>=535)key(Key::R);
                }
                return;
            }
            int tabHit=display_tab_hit(x,y);
            int rendererSection=display_renderer_section(settingsPage());
            if(tabHit>=0)changeSettingsTab(tabHit);
            else if(display_has_pager(rendererSection) && y>=64 && y<95 && x>=22 && x<337) {
                turnPage(x<178?-1:1);
            }
            else if(prefs.paged() && !hub && y>=64 && y<95 && x>=22 && x<337) {
                turnPage(x<178?-1:1);
            }
            else if(hub) {
                int hit=Hub::hit(x,y);
                if(y>=Hub::modsY && y<Hub::top+Hub::step && x>=Hub::modsX && x<618)key(Key::Y);
                else if(hit>=0) {
                    tile=hit;
                    openTile();
                } else if(y>=424 && y<470) {
                    if(x>=22 && x<136)key(Key::B);
                    else if(x>=144 && x<318)key(Key::X);
                    else if(x>=326 && x<484)key(Key::SELECT);
                    else if(x>=492 && x<618)key(Key::A);
                }
            }
            else if(y>=59 && y<97 && x>=(rendererSection>0?344:S::scope))key(Key::Y);
            else if (y>=S::top && y<S::top+S::height) {
                if (S::hit(x,S::back,S::side)) key(Key::B);
                else if (settingAction && S::hit(x,S::center,S::span))key(Key::A);
                else if (S::hit(x,S::reset,S::side)) key(Key::X);
                else if (!empty() && !package() && prefs.section()==DISPLAY_COMMON && S::hit(x,S::center,S::span)) {
                    if(prefs.row!=peel::modRow)key(Key::A);
                    else if(!prefs.shared.root.empty())key(Key::SELECT);
                }
                else if ((display_has_pager(rendererSection) || prefs.section()==2 || prefs.section()==3) && S::hit(x,S::credits,S::half)) key(Key::SELECT);
                else if (S::hit(x,S::center,(display_has_pager(rendererSection) || prefs.section()==2 || prefs.section()==3)?S::half:S::span)) key(Key::START);
            }
            else if (y>=S::list && y<S::top && x>=22 && x<618 && (y-S::list)%prefs.pitch()<prefs.pitch()-prefs.rowGap()) {
                int section=prefs.section();
                int line=(y-S::list)/prefs.pitch();
                if(prefs.paged()) {
                    if(line>=S::pageRows)return;
                    line+=prefs.pageStart(appRow);
                }
                if(section==3 && line<2){
                    calFocus=line==0;mapFocus=!calFocus;key(Key::A);return;
                }
                if(display_page(section)) {
                    if(line>=prefs.visibleCount(section)+display_action_count(section))return;
                    focusLine(section,line);
                    if(settingAction)openSettingAction();
                    else if(x>=348)adjustSetting(x<475?-1:1);
                    return;
                }
                int next=prefs.first(section)+line-(section==3?2:0);
                if (next>=peel::sections[section+1]) {
                    if(section==2 && next<peel::sections[3]+prefs.systemExtras()){
                        bool miiFocused=appRow==next-peel::sections[3]+1;
                        appRow=next-peel::sections[3]+1;prefs.row=peel::sections[3]-1;
                        if(prefs.isMii(appRow) && x<348 && miiFocused)openMiis();
                        else if(x>=348)appChange(x<475?-1:1);
                    }
                    return;
                }
                appRow=0;
                mapFocus=calFocus=false;prefs.row=next;
                if (x>=348) prefs.change(x<475?-1:1);
            }
            return;
        }
        if (y>=18 && y<78) {
            if (x<88) key(installing()?Key::L:Key::LEFT);
            else if (x>=552) key(installing()?Key::R:Key::RIGHT);
            else { query.clear(); filter(std::clamp((x-tabX())/tabStep,0,tabCount()-1)); }
        } else if(installing()) {
            if(x<22 || x>=618)return;
            if(y>=88 && y<388 && (y-88)%60<54) {
                int i=cursor/rows*rows+(y-88)/60;
                if(i<int(visible.size())) {select(i);key(Key::A);}
            } else if(y>=410 && y<470) {
                if(x<162) key(Key::B);
                else if(x>=440) key(Key::A);
                else if(x>=178 && x<420) key(x<299?Key::LEFT:Key::RIGHT);
            }
        } else if (y>=90 && y<218 && x>=510) favorite();
        else if (y>=90 && y<218 && x>=22 && x<510 && !empty()) key(Key::MENU);
        else if (y>=234 && y<326 && x>=22 && x<618 && !empty()) {
            int col=x>=320;
            prefs.local=!empty();
            prefs.row=col;
            prefs.change(x < (col?474:166) ? -1 : 1);
        } else if (y>=LaunchRow::shelf && y<LaunchRow::shelf+LaunchRow::height) {
            tapLaunch(x);
        } else if (y>=424 && x>=466 && updates.state==Updates::Available) updates.show();
        else if (y>=424 && x<155) {if(!onlyTouch || !query.empty())key(Key::B);}
        else if (y>=424 && x>=167 && x<465) key(Key::SELECT);
    }
};
