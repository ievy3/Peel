// The picker owns both panels only until a selection is made. Launching Peel
// replaces this process so the library, fonts and panel buffers leave RAM.
#include "include/peel_paths.h"
#include "src/input.h"
#include "src/kms.h"
#include "rnds/RndsRaster.h"
#include <algorithm>
#include <ctime>
#include <cctype>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <png.h>
#include <poll.h>
#include <stdexcept>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>

namespace fs = std::filesystem;
using std::string;
using std::vector;
using banana::Key;
using banana::InputEvent;
#include "settings.h"
#include "plugin-choice.h"
#include "sound.h"
#include "play-card/help-wrap.h"
#include "install-index.h"
#include "update-backup.h"

struct Item {
    fs::path file;
    string title, source;
    bool builtIn=false;
};

struct Labels {
    string test, bundled, hint;
    peel::Language lang;
};

static Labels language(const string& lang) {
    if (lang == "ko") return {"화면 및 입력 테스트", "내장 홈브루",
        "SD 카드의 roms/3ds 폴더에 게임을 넣어 주세요.", peel::KO};
    if (lang == "zh-cn") return {"屏幕和按键测试", "内置自制程序",
        "请将游戏放入 SD 卡的 roms/3ds 文件夹。", peel::CN};
    if (lang == "zh-hant") return {"螢幕和按鍵測試", "內建自製程式",
        "請將遊戲放入 SD 卡的 roms/3ds 資料夾。", peel::TW};
    return {"Display & input test", "Built-in homebrew",
        "Add games to roms/3ds on either SD card.", peel::EN};
}

static Item inputTest(const Labels& words) {
    return {fs::absolute("probe.3dsx"),words.test,"probe.3dsx",true};
}

#ifdef PEEL_GAME_FOLDERS
#include "game-folders.h"
#else
static void scan(vector<Item>& games, const fs::path& root, const string& card) {
    std::error_code ec;
    fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
    for (; it != end; it.increment(ec)) {
        auto p = it->path();
        if (p.filename().string().front() == '.' || it->is_symlink(ec) || it.depth() >= 8) {
            it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file(ec)) continue;
        string ext = p.extension();
        for (auto e : {".3ds", ".cci", ".cxi", ".3dsx", ".zcci", ".cia"}) {
            if (strcasecmp(ext.c_str(), e)) continue;
            games.push_back({p, p.stem(), card + "  /  " + p.lexically_relative(root).string()});
            break;
        }
    }
}
#endif

// Only base-title content 0 is playable. Updates, manuals, DLC and arbitrary
// .app files on the ROM cards must never be treated as standalone games.
static void installedGames(vector<Item>& items, const fs::path& root) {
    std::error_code ec;
    if (!peel::graphics::Folder(root) || fs::canonical(root,ec)!=root || ec) return;
    for (fs::directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;
         !ec && it!=end; it.increment(ec)) {
        auto low=it->path().filename().string();
        if(low.size()!=8 || low.find_first_not_of("0123456789abcdefABCDEF")!=string::npos ||
           !peel::graphics::Folder(it->path())) continue;
        auto dir=it->path()/"content";
        if(!peel::graphics::Folder(dir)) continue;
        uint64_t tid=0x0004000000000000ULL | strtoull(low.c_str(),nullptr,16);
        int best=-1;
        fs::path file;
        std::error_code err;
        for(fs::directory_iterator f(dir,fs::directory_options::skip_permission_denied,err);
            !err && f!=end; f.increment(err)) {
            auto path=f->path();
            if(path.extension()!=".tmd" || !fs::is_regular_file(fs::symlink_status(path,err))) continue;
            std::ifstream in(path,std::ios::binary);
            unsigned char b[4],body[0x9c4+48];
            if(!in.read((char*)b,4) || b[0] || b[1]!=1 || b[2] || b[3]>5) continue;
            const int offsets[]={0x240,0x140,0x80};
            in.seekg(offsets[b[3]%3]);
            if(!in.read((char*)body,sizeof body)) continue;
            uint64_t id=0;
            for(int j=0;j<8;++j) id=(id<<8)|body[0x4c+j];
            int version=body[0x9c]*256+body[0x9d];
            auto chunk=body+0x9c4;
            if(tid!=id || version<=best || !(body[0x9e]||body[0x9f]) || chunk[4] || chunk[5]) continue;
            char name[16];
            snprintf(name,sizeof name,"%02x%02x%02x%02x.app",chunk[0],chunk[1],chunk[2],chunk[3]);
            auto app=dir/name;
            if(fs::is_regular_file(fs::symlink_status(app,err)) && banana::read3dsProgramId(app)==tid) {
                best=version;file=app;
            }
            err.clear();
        }
        if(best<0) continue;
        string title;
        auto label=fs::path(PEEL_DATA_ROOT "/installed")/(low+".name");
        if(fs::is_regular_file(fs::symlink_status(label,err))) {
            std::ifstream readLabel(label);std::getline(readLabel,title);
        }
        if(title.empty() || title.size()>255) title="3DS · "+low;
        items.push_back({file,title,"SD 1  /  Installed/"+low+".app"});
    }
}

inline bool packageFile(const Item& item);
static vector<Item> library(const Labels& words) {
    vector<Item> items;
    const fs::path main = "/data/roms";
#ifdef PEEL_GAME_FOLDERS
    GameFolders folders(items);
    folders.card(main / "3ds", "SD 1");
#else
    scan(items, main / "3ds", "SD 1");
#endif
    std::ifstream sd("/run/banana/sd2/roms");
    string second;
    std::error_code ec;
    if (std::getline(sd, second) && fs::path(second).is_absolute() && !fs::equivalent(main, second, ec))
#ifdef PEEL_GAME_FOLDERS
        folders.card(fs::path(second) / "3ds", "SD 2");
#else
        scan(items, fs::path(second) / "3ds", "SD 2");
#endif
#ifdef PEEL_GAME_FOLDERS
    folders.added();
#endif
    installedGames(items,InstallInfo::titlesRoot()/"00040000");
    items.push_back(inputTest(words));
    try {
        auto names=peel::read(peel::namesPath);
        for(auto& game:items)if(!packageFile(game)){
            auto name=peel::displayName(names,peel::profile(game.source).stem().string());
            if(!name.empty())game.title=name;
        }
    }catch(...){fprintf(stderr,"Could not read display names\n");}
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        if(a.builtIn!=b.builtIn) return !a.builtIn;
        int cmp = strcasecmp(a.title.c_str(), b.title.c_str());
        return cmp ? cmp < 0 : a.file < b.file;
    });

    return items;
}

#include "play-card/card.h"
#include "play-card/screen-idle.h"
#include "catalog.h"
#include "artwork.h"
#include "view.h"
#ifndef PEEL_TOP_WIDTH
// Only a display backend with separate canvas widths can offer a wider upper panel.
#define PEEL_TOP_WIDTH(display) 0
#endif

static string env(const char* name, const char* fallback) {
    const char* value = getenv(name);
    return value && *value ? value : fallback;
}

struct Launch {
    fs::path file;
    string tab, id, query;
};

static int findGame(const vector<Item>& items, const fs::path& file) {
    for(int i=0;i<int(items.size());++i) {
        std::error_code ec;
        if(!items[i].builtIn && !packageFile(items[i]) && fs::equivalent(items[i].file,file,ec) && !ec) return i;
    }
    return -1;
}

// Compare visible state once per key or completed gesture, including touch shortcuts.
struct Feedback {
    int tab, cursor, row, letter, revision;
    bool managing, hub, calibration, credits;
    int tile,modCursor,buttonState;
    static int buttons(const Catalog& m){
        return m.mapping.open?100+int(m.mapping.page)+m.mapping.row*4+m.mapping.cursor*64:int(m.mapFocus);
    }
    bool modList;
    string modChoice;
    bool lab, confirmed, vulkan;
    int labPage;
    bool updating; int updateRevision;
    bool reading; int noteIndex;
    bool editing, searching, local, favorite, card;
    string query, value, fontSelection;
    int dialog,dialogRow,appRow,volume,sortMode,slot;
    bool diagnostics,indicator,achievements,animations,learningOpen,learningArmed;
    int learningIndex;
    explicit Feedback(const Catalog& m)
        : tab(m.tab), cursor(m.cursor), row(m.settingAction?-m.settingAction:m.prefs.row), letter(m.search.cursor), revision(m.lab.revision), managing(m.tools.open),
          hub(m.hub), calibration(m.calFocus), credits(m.credits), tile(m.tile), modCursor(m.mods.cursor), buttonState(buttons(m)), modList(m.mods.active), modChoice(m.prefs.shared.profile), lab(m.lab.open), confirmed(m.lab.confirm), vulkan(m.vulkan.open), labPage(m.lab.page), updating(m.updates.open), updateRevision(m.updates.revision),
          reading(m.updates.reading()), noteIndex(m.updates.notes().selected),
          editing(m.editing), searching(m.searching), local(m.prefs.local),
          favorite(m.star(m.index())), card(m.cardOpen), query(m.query), value(m.prefs.value(m.prefs.row,peel::EN)),
          fontSelection(peel::GameFonts::selected(m.prefs)),dialog(m.session.page),dialogRow(m.session.row),appRow(m.appRow),volume(m.prefs.menuVolume()),sortMode(int(m.prefs.order())),slot(m.resume),
          diagnostics(m.prefs.diagnostics()),indicator(m.prefs.indicator()),achievements(m.prefs.achievements()),animations(m.prefs.animations()),learningOpen(m.learning.open),learningArmed(m.learning.confirm),learningIndex(m.learning.row*32+m.learning.selected) {}
    peel::Cue after(const Catalog& m) const {
        using peel::Cue;
        if(!vulkan && m.vulkan.open)return Cue::Select;
        if(vulkan && !m.vulkan.open && !m.prefs.failed && value==m.prefs.value(m.prefs.row,peel::EN))return Cue::Back;
        if(slot!=m.resume)return slot<0?Cue::Select:m.resume<0?Cue::Back:Cue::Move;
        if(editing && m.editing && m.appRow && m.prefs.local && (m.prefs.failed || !m.fonts.rejected.empty()))return Cue::Unavailable;
        if(editing && m.editing && (fontSelection!=peel::GameFonts::selected(m.prefs) || diagnostics!=m.prefs.diagnostics() || indicator!=m.prefs.indicator() || achievements!=m.prefs.achievements() || animations!=m.prefs.animations() || appRow!=m.appRow || volume!=m.prefs.menuVolume() || sortMode!=int(m.prefs.order())))
            return Cue::Move;
        if(learningOpen!=m.learning.open)return m.learning.open?Cue::Select:Cue::Back;
        if(learningOpen) {
            if(m.learning.notice)return m.learning.notice>0?Cue::Saved:Cue::Unavailable;
            if(learningArmed!=m.learning.confirm)return learningArmed?Cue::Back:Cue::Select;
            return learningIndex!=m.learning.row*32+m.learning.selected?Cue::Move:Cue::Silent;
        }
        if(buttonState!=buttons(m))return m.mapping.failed?Cue::Unavailable:
            (buttonState>=100 && !m.mapping.open?Cue::Back:Cue::Move);
        if(dialog!=m.session.page)return m.session.page?Cue::Select:Cue::Back;
        if(dialog)return dialogRow!=m.session.row?Cue::Move:m.session.notice<0?Cue::Unavailable:Cue::Select;
        if(modList!=m.mods.active) {
            if(!modList)return Cue::Select;
            return modChoice==m.prefs.shared.profile?Cue::Back:Cue::Saved;
        }
        if(modList)return m.mods.failed?Cue::Unavailable:modCursor!=m.mods.cursor?Cue::Move:Cue::Silent;
        if (reading!=m.updates.reading()) return reading?Cue::Back:Cue::Select;
        if (reading) return noteIndex!=m.updates.notes().selected?Cue::Move:Cue::Silent;
        if (managing!=m.tools.open) return managing?Cue::Back:Cue::Select;
        if (managing) return m.tools.armed?Cue::Select:Cue::Move;
        if (credits!=m.credits) return credits?Cue::Back:Cue::Select;
        // Manage and calibration have their own focus outside the settings rows.
        if (editing && m.editing && (hub!=m.hub || tile!=m.tile || calibration!=m.calFocus))
            return Cue::Move;
        if (editing && hub && !m.editing && m.installing()) return Cue::Select;
        if (updating!=m.updates.open) return updating?Cue::Back:Cue::Select;
        if (updating) return updateRevision!=m.updates.revision?Cue::Move:Cue::Silent;
        if (m.launch) return Cue::Select;
        if (lab!=m.lab.open) return m.lab.open ? Cue::Select : Cue::Back;
        if (lab && revision!=m.lab.revision) {
            if (m.lab.error) return Cue::Unavailable;
            if (m.lab.saved) return Cue::Saved;
            if (m.lab.confirm || labPage!=m.lab.page) return Cue::Select;
            if (confirmed) return Cue::Back;
            return Cue::Move;
        }
        if (card!=m.cardOpen) return m.cardOpen ? Cue::Select : Cue::Back;
        if (m.back || (editing && !m.editing) || (searching && !m.searching && query!=m.query)
            || (!searching && !m.searching && query!=m.query)) return Cue::Back;
        if (editing!=m.editing || searching!=m.searching || favorite!=m.star(m.index())
            || (editing && local!=m.prefs.local) || query!=m.query) return Cue::Select;
        if (cursor!=m.cursor || tab!=m.tab || row!=(m.settingAction?-m.settingAction:m.prefs.row) || letter!=m.search.cursor) return Cue::Move;
        if (editing && m.prefs.failed) return Cue::Unavailable;
        return value!=m.prefs.value(m.prefs.row,peel::EN) ? Cue::Saved : Cue::Silent;
    }
};

// A touch on the upper screen, where a device has one that belongs to the app.
struct TopTouch {
    bool down=false, moved=false, pulling=false;
    int hit=-1;
    float x0=0, y0=0, x=0, speed=0; // in 640-unit coordinates, and units in a millisecond
    double t=0;
    int64_t since=0;
};
static constexpr int holdTime=450; // ms

static Launch prepare(Catalog& model, const vector<Item>& items);

static Launch choose(int argc, char** argv) {
    setenv("PEEL_KEYBOARD_PREF",PEEL_DATA_ROOT "/keyboard-language.cfg",0);
    peel::Preferences settings;
    auto locale=settings.interfaceLanguage();
    auto words=language(locale);
    const Item noSelection{};
    auto items=library(words);
    Catalog model(items,std::move(settings));
    const auto sounds=model.prefs.system.find("sounds");
    peel::MenuAudio audio(sounds==model.prefs.system.end() || sounds->second!="off");
    if (argc==5 && string(argv[1])=="--return")
        model.restore(std::atoi(argv[2]),argv[3],argv[4]);
    // One game, named by the BananaOS game list. Only its resume question needs the screen.
    const bool starting=argc==3 && string(argv[1])=="--start";
    if(starting) {
        const int found=findGame(items,argv[2]);
        if(found<0) return {{},"unknown",{},{}};
        model.restore(0,model.keys[found],"");
        if(model.empty() || model.index()!=found) return {{},"unknown",{},{}};
        model.askLaunch();
        if(model.launch) return prepare(model,items);
    }
    const bool sameTitle=argc==5 && string(argv[1])=="--return" && !model.empty() && !model.package() &&
                         model.keys[model.index()]==argv[3];
    if(sameTitle)try {
        auto& s=model.session;
        auto& p=model.prefs;
        p.prepare(items[model.index()].file);
        if(getenv("PEEL_KEEP_GOOD"))peel::lab::countExit(p,true);
        else if(getenv("PEEL_TRACK_FAILURE"))peel::lab::countExit(p,false);
        if(getenv("PEEL_TRIAL_OK") && s.compare(p,words.lang) &&
           peel::read(p.path.string()+".trial")==s.recovered) {
            s.review=s.successfulTrial=true;
            s.show(SessionTools::Overrides);
        } else if(getenv("PEEL_KEEP_GOOD"))SessionTools::remember(p);
        else if(getenv("PEEL_FAILURE"))s.compare(p,words.lang);
    }catch(...){model.session.previous=false;}
    unsetenv("PEEL_TRACK_FAILURE");unsetenv("PEEL_TRIAL_OK");unsetenv("PEEL_KEEP_GOOD");
    if(sameTitle && getenv("PEEL_FAILURE")) {
        model.session.reason=atoi(getenv("PEEL_FAILURE"));
        model.session.rendererTried=getenv("PEEL_RENDERER_TRIED")!=nullptr;
        auto& s=model.session;
#ifdef PEEL_BACKGROUND_SAVE
        s.checkSaves(items[model.index()].file);
        // 137: Android ended the game, but not the library.
        if((s.reason==77 || s.reason==137) && s.findRescue(model.slots,model.prefs))
#else
        if(s.reason==77 && s.findRescue(model.slots,model.prefs))
#endif
            s.offerResume(model.slots,model.prefs);
        else s.show(SessionTools::Recovery,LibraryTools::helper && s.reason>=128 && model.prefs.diagnostics()?3:
                    s.reason==73 || s.reason==78?0:s.previous?4:
                    s.suggestsOther(model.prefs)?2:1);
    }
    if(argc==5 && string(argv[1])=="--return" && !model.empty() && !model.package() &&
       model.keys[model.index()]==argv[3] && !model.session.page && getenv("PEEL_SHOW_ADVICE")) {
        model.cardOpen=true;
        model.lab.start(model.prefs,items[model.index()].file);
        model.lab.go(2,model.prefs);
        if(!model.lab.guided(model.prefs))model.lab.flipAdvice=true;
    }
    unsetenv("PEEL_SHOW_ADVICE");unsetenv("PEEL_FAILURE");unsetenv("PEEL_RENDERER_TRIED");
    model.welcome=argc==1 && !model.history.count("welcome.015");
    const bool updated=argc==2 && string(argv[1])=="--updated";
#if PEEL_UPDATES
    if (argc==1 || updated) model.showNewVersion();
#endif
    if (argc==1) model.interruptedRun();
    auto& updates=model.updates;
    if (updates.startup && argc==1 && updates.state==Updates::Idle) updates.start("check");
#ifdef PEEL_UPDATE_PAGE
    if (argc==5) updates.resume("/run/peel-update"); // written by UpdateCheck.java
#endif
    banana::Display display;
    string error;
    for(int retry=0;!display.open(env("BANANA_TOP", "DSI-2"),error);++retry) {
        if(retry>=2) throw std::runtime_error(error);
        fprintf(stderr,"Display retry %d\n",retry+1);
        usleep(250000);
    }
    View view(display.width(), display.height(), words.lang, PEEL_TOP_WIDTH(display));
    model.columns=view.gridColumns();
    TopTouch top;
    banana::Input input;
    // Panels off after some idle minutes, as in games. A game that died in the dark left a note.
    static screen_idle idle{};
    idle.dir="/sys/class/backlight"; idle.note="/run/peel-dark";
    screen_idle_recover(&idle);
    struct LitAtExit { ~LitAtExit() { screen_idle_active(&idle,0); } } litAtExit;
    // The BananaOS menu ends an app with SIGTERM, which skips the line above.
    struct sigaction ending{};
    ending.sa_handler=[](int s) { screen_idle_ending(&idle); raise(s); };
    ending.sa_flags=SA_RESETHAND;
    for (int s:{SIGTERM,SIGINT,SIGHUP}) sigaction(s,&ending,nullptr);
    auto idleClock=[]{ timespec t{}; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; };
    auto open = [&] { input.open(env("BANANA_TOUCH", "fe5e0000.i2c"), view.w, view.h); };
    open();
    int downX=-1, downY=-1;
    bool redraw=true, firstFrame=true;
    time_t minute=0;
    while (!(starting && !model.session.page) && !model.namesChanged && !model.launch && !model.back && !model.tools.restart && updates.state!=Updates::Restart) {
        int fds[32];
        int n = input.fds(fds, 32);
#ifdef PEEL_TOP_SIZE
        if (!display.flipPending()) {
            // The window may turn, and a gamepad may come or go.
            int width=0, height=0;
            const bool touch=PEEL_TOP_SIZE(&width,&height);
            const int before[]={view.topW,view.topH};
            if(view.fit(width,height,touch)) {
                model.columns=view.gridColumns();
                model.shelfRows=view.gridRows();
                model.onlyTouch=touch;
                if (!display.upper(view.topW,view.topH)) throw std::runtime_error("No memory for the display");
                if (before[0]!=view.topW || before[1]!=view.topH) top=TopTouch{}; // else a finger has just taken over
                redraw=true;
            }
        }
#endif
#ifdef PEEL_GAME_FOLDERS
        // The player has chosen other folders. Nothing that is being typed or asked may get lost.
        if (!firstFrame && !model.welcome && !model.renaming && !model.searching && !model.session.page &&
            !model.mapping.open && !model.tools.cal.active && PEEL_FOLDERS_CHANGED()) {
            model.namesChanged=true;
            continue;
        }
#endif
        if (!model.editing && time(nullptr)/60!=minute) redraw=true;
        if (redraw && !display.flipPending()) {
            minute=time(nullptr)/60;
            view.rise=View::onShelf(model)?0:(view.topH-view.h)/2;
            view.light=model.prefs.light();
            view.animations=model.prefs.animations();
            auto next=model.prefs.interfaceLanguage();
            if (locale!=next) {
                locale=next;
                const bool defaultName=items.back().title==words.test;
                words=language(locale);
                view.setLanguage(words.lang);
                if(defaultName) {
                    items.back().title=words.test;
                    model.search=TitleSearch(items);
                }
            }
            if (updates.reading()) {
                view.whatsNew(words,updates);
            } else if (updates.open) {
                view.software(words,updates);
            } else if (model.welcome || model.mi.page) {
                view.render(words,model);
            } else if (model.credits) {
                view.showCredits(words,updates.current);
                fprintf(stderr,"Credits opened\n");
            } else if (model.editing) {
                auto& prefs=model.prefs;
                if(model.calFocus && !model.hub) model.preview.pollPad(fds,n);
                view.settings(words, model.empty()?noSelection:items[model.index()], prefs, model.empty(),&model);
                auto& o = peel::options[prefs.row];
                if(!model.settingAction && !model.appRow && !model.calFocus && !model.mapFocus && !model.hub) fprintf(stderr, "Settings %s %s=%s%s\n", (prefs.row==peel::modRow || (!peel::sharedGraphics(prefs.row) && prefs.local)) ? "game" : "global",
                    o.key.c_str(), prefs.row==peel::modRow ? prefs.shared.profile.c_str() : o.choices[prefs.index(prefs.row,prefs.local)].value.c_str(),
                    prefs.failed ? " save failed" : "");
            } else {
                view.render(words,model);
                if(!model.tools.cal.active) fprintf(stderr, "Library: %d games, selected %d, tab %d, visible %zu\n",
                    model.playable, model.cursor+1, model.tab, model.visible.size());
            }
            banana::Damage full{0,0,view.w,view.h};
            view.keepPull(model);
            banana::Damage damage[] = {{0,0,view.topW,view.topH},full};
            auto stamp=View::ticks();
            view.changeScene(View::sceneFor(model),stamp);
            const uint32_t* screens[] = {view.panels[0].data(),view.lowerFrame(stamp,damage[1])};
            if (!display.present(screens, damage)) throw std::runtime_error("Display update failed");
            if (firstFrame) {
                if (updated || argc==1) {
                    peel::finishUpdate(PEEL_DATA_ROOT "/updates",updated);
                    if (updates.previous.empty())
                        updates.loadBackup();
                }
                firstFrame=false;
            }
            redraw = false;
        }
        if(!redraw && !display.flipPending() && view.nextTick && View::ticks()>=view.nextTick) {
            banana::Damage damage[2]{};
            auto stamp=View::ticks();
            view.animate(stamp,damage,true);
            view.movePull(stamp,damage[0]);
            const uint32_t* screens[]={view.panels[0].data(),view.lowerFrame(stamp,damage[1])};
            if ((!damage[0].empty() || !damage[1].empty()) && !display.present(screens,damage))
                throw std::runtime_error("Title update failed");
        }
        pollfd events[35] = {{display.pollFd(), POLLIN, 0}};
        for (int i=0; i<n; ++i) events[i+1] = {fds[i], POLLIN, 0};
        int timeout=model.editing?-1:int((60-time(nullptr)%60)*1000);
        if (view.nextTick && !display.flipPending())
            timeout=view.animationTimeout(timeout,View::ticks());
        events[n+1]={updates.fd,POLLIN,0};
        events[n+2]={model.tools.fd,POLLIN,0};
        if(model.tools.open && model.tools.page==2 && !display.flipPending()) {
            int interval=model.tools.cal.active?33:1000;
            timeout=timeout<0?interval:std::min(timeout,interval);
        }
        idle.limit=getenv("PEEL_SCREEN_OFF_TEST")?atof(getenv("PEEL_SCREEN_OFF_TEST")):model.prefs.screenOff()*60;
        if (idle.limit>0) timeout=timeout<0?1000:std::min(timeout,1000);
        if (top.down && !top.moved && top.hit>=0) {
            const int left=int(std::max<int64_t>(0,top.since+holdTime-View::ticks()));
            timeout=timeout<0?left:std::min(timeout,left);
        }
        screen_idle_tick(&idle,idleClock(),0);
        if (poll(events, n+3, timeout) < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("Input polling failed");
        }
        if (top.down && !top.moved && top.hit>=0 && View::ticks()-top.since>=holdTime) {
            // Held: the play card of that game.
            if (View::onShelf(model) && !model.searching && top.hit<int(model.visible.size())) {
                Feedback before(model);
                model.select(top.hit);
                model.key(Key::MENU);
                audio.play(before.after(model),model.prefs.menuVolume());
                redraw=true;
            }
            top=TopTouch{};
        }
        if (model.tools.open && model.tools.page==2 && !display.flipPending()) redraw=true;
        if (model.tools.cal.active) model.tools.cal.pollPad(fds,n);
        if(model.editing && (model.calFocus || model.mapping.open) && !model.hub && !model.updates.open) {
            auto& info=model.preview;
            int x=info.raw[0],y=info.raw[1];
            bool online=info.connected;
            int right[2]{};
            info.pollPad(fds,n,model.mapping.open && peel::dualStick(view.w)?right:nullptr);
            if(model.mapping.open){
                if(model.mapping.rx!=right[0] || model.mapping.ry!=right[1])redraw=true;
                model.mapping.rx=right[0]; model.mapping.ry=right[1];
                model.mapping.sx=info.connected?stick_scale(info.axes[0],info.raw[0],info.saved):0;
                model.mapping.sy=info.connected?stick_scale(info.axes[1],info.raw[1],info.saved):0;
            }
            if(online!=info.connected || x!=info.raw[0] || y!=info.raw[1])redraw=true;
        }
        if (events[n+2].revents) {
            model.tools.drain(); model.toolsDone(); redraw=true;
            if (model.tools.refresh) {
                model.tools.refresh=false;
                model.select(model.cursor);
            }
            if (!model.tools.busy() && !model.tools.notice.empty())
                audio.play(model.tools.notice=="error"?peel::Cue::Unavailable:peel::Cue::Saved,model.prefs.menuVolume());
        }
        if (events[0].revents & POLLIN) display.handleEvents();
        if (events[n+1].revents) {
            updates.drain();
            redraw=true;
        }
        for (int i=0; i<n; ++i) {
            if (!events[i+1].revents) continue;
            input.read(fds[i], [&](const InputEvent& e) {
                if (model.namesChanged || model.launch || model.back) return;
                // The press or touch that lights the panels does nothing else.
                if (e.type==InputEvent::PRESS || e.type==InputEvent::TOUCH_DOWN) {
                    if (screen_idle_active(&idle,idleClock())) { downX=-1; return; }
                }
                if(model.mapping.open && e.code!=-1 && (e.type==InputEvent::PRESS || e.type==InputEvent::RELEASE)){
                    uint16_t bit=e.code==BTN_TL2?4096:e.code==BTN_TR2?8192:physicalButton(e.key);
                    if(e.type==InputEvent::PRESS)model.mapping.live|=bit;
                    else model.mapping.live&=~bit;
                    redraw=true;
                }
                if (e.type==InputEvent::PRESS) {
                    // Keep the D-pad available while the stick drives the live gauge.
                    if(e.code==-1 && model.editing && (model.calFocus || model.mapping.open) && !model.hub && !updates.open) return;
                    downX=-1;
                    top=TopTouch{}; view.pull=View::Pull{};
                    Feedback before(model);
                    // L2 and R2 turn the pages of a long list, as in the pause menu.
                    const int turn=e.code==BTN_TL2?-1:e.code==BTN_TR2?1:0;
                    if(!turn || !model.turnPage(turn)) model.key(e.key);
                    audio.play(before.after(model),model.prefs.menuVolume());
                    redraw=true;
#ifdef PEEL_TOP_SIZE
                } else if (e.screen==0) {
                    const float x=e.x*view.topW/view.w/view.scale-(view.topW-view.w)/2/view.scale, y=e.y*view.topH/view.h/view.scale;
                    if (!View::onShelf(model)) { top=TopTouch{}; return; }
                    if (e.type==InputEvent::TOUCH_DOWN) {
                        if (view.pull.on) { view.pull=View::Pull{}; redraw=true; }
                        top=TopTouch{};
                        top.down=true; top.x0=top.x=x; top.y0=y; top.t=e.t; top.since=View::ticks();
                        top.hit=view.shelfHit(model,int(x),int(y));
                    } else if (!top.down) {
                        return;
                    } else if (e.type==InputEvent::TOUCH_MOVE) {
                        const float dx=x-top.x0, dy=y-top.y0;
                        if (e.t>top.t) { top.speed=.6f*top.speed+.4f*(x-top.x)/float(e.t-top.t); top.x=x; top.t=e.t; }
                        if (!top.moved && std::max(std::abs(dx),std::abs(dy))>14) {
                            top.moved=true;
                            top.pulling=std::abs(dx)>std::abs(dy) && !redraw && int(model.visible.size())>model.page();
                        }
                        if (top.pulling) view.pullTo(model,int(dx*view.scale));
                    } else if (e.type==InputEvent::TOUCH_UP) {
                        Feedback before(model);
                        if (top.pulling && view.pull.on) {
                            if (e.t-top.t>80) top.speed=0; // it had stopped
                            const int side=x<top.x0?1:-1;
                            const bool far=std::abs(x-top.x0)>140 || (std::abs(top.speed)>.5f && (top.speed<0)==(side>0));
                            const bool turn=far && side==view.pull.side && view.hasPage(model,side);
                            view.letPull(turn);
                            if (turn) model.select((model.cursor/model.page()+side)*model.page());
                        } else if (!top.moved && top.hit>=0 && top.hit<int(model.visible.size())) {
                            if (model.searching) { model.select(top.hit); model.searching=false; }
                            else if (top.hit==model.cursor) model.key(Key::A);
                            else model.select(top.hit);
                        }
                        top=TopTouch{};
                        audio.play(before.after(model),model.prefs.menuVolume());
                        redraw=true;
                    }
#endif
                } else if (e.screen==1) {
                    int x=int(e.x/view.scale), y=int(e.y/view.scale);
                    if (e.type==InputEvent::TOUCH_DOWN) { downX=x; downY=y; }
                    if (e.type==InputEvent::TOUCH_UP && downX>=0) {
                        Feedback before(model);
                        if (abs(x-downX)<16 && abs(y-downY)<16) model.tap(downX,downY);
                        else if (!model.editing && !model.searching && !model.lab.open && abs(x-downX)>72 && abs(y-downY)<60)
                            model.key(x<downX?Key::RIGHT:Key::LEFT);
                        audio.play(before.after(model),model.prefs.menuVolume());
                        downX=-1;
                        redraw=true;
                    }
                }
            });
        }
        if (input.rescanDue()) open();
    }
    if(model.namesChanged)return {{},"retitle",model.reloadKey(),std::to_string(model.tab)};
    if (model.tools.restart) {
        // Let an outstanding flip finish, but never wait indefinitely for a dark panel.
        for (int i=0;i<5 && display.flipPending();++i) {
            pollfd p{display.pollFd(),POLLIN,0};
            if (poll(&p,1,40)>0 && (p.revents&POLLIN)) display.handleEvents();
        }
        display.restartPanels();
        return {{},"reconnect",model.empty()?"":model.keys[model.index()],model.query};
    }
    if (updates.state==Updates::Restart) return {{},"restart",{},{}};
    if (model.back || model.empty() || (starting && !model.launch)) return {};
    return prepare(model,items);
}

static Launch prepare(Catalog& model, const vector<Item>& items) {
    const Item& chosen=items[model.index()];
    if (packageFile(chosen)) throw std::runtime_error("CIA packages cannot be launched");
    // Scope this diagnostic to cartridge dumps. A successful read does not
    // imply that the core accepts the container. Never log the file name.
    unsetenv("PEEL_INPUT_PROBE");
    const auto ext=chosen.file.extension().string();
    if(!strcasecmp(ext.c_str(),".3ds") || !strcasecmp(ext.c_str(),".cci")) {
        std::error_code ec;
        string result=chosen.source.rfind("SD 2",0)==0?"sd2":"sd1";
#ifdef PEEL_GAME_FOLDERS
        if(GameFolders::own(chosen.source))result="folder";
#endif
        if(!fs::is_regular_file(chosen.file,ec))result+=" missing";
        else {
            std::ifstream in(chosen.file,std::ios::binary);
            char header[512];
            result+=in.read(header,sizeof header)?" readable":in.eof()?" short":" unreadable";
        }
        setenv("PEEL_INPUT_PROBE",result.c_str(),1);
    }else if(!fs::is_regular_file(chosen.file))throw std::runtime_error("Game no longer available");
    if (setenv("PEEL_MAP_TITLE",chosen.title.c_str(),1)!=0 ||
        setenv("PEEL_GAME_SETTINGS",model.prefs.path.c_str(),1)!=0)
        throw std::runtime_error("Could not select game profile");
    unsetenv("PEEL_RESTORE_MODE");
    unsetenv("PEEL_QUICK_LOAD");unsetenv("PEEL_QUICK_SAVE");unsetenv("PEEL_AUTO_RESUME");
    unsetenv("PEEL_RETRY");unsetenv("PEEL_MOD_DIR");
    unsetenv("PEEL_ADVICE");unsetenv("PEEL_ADVICE_ORIGINAL");
    if(!model.lab.trialChange.empty()) {
        if(setenv("PEEL_RETRY","advice",1) || setenv("PEEL_ADVICE",model.lab.trialChange.c_str(),1))
            throw std::runtime_error("Cannot prepare performance test");
    } else if(model.session.retry) {
        setenv("PEEL_RETRY",model.session.retry==1?"mods":model.session.retry==3?"last":model.session.retry==4?"renderer":"safe",1);
        if(model.session.retry==4)
            setenv("PEEL_RETRY_RENDERER",SessionTools::otherRenderer(model.prefs)?"vulkan":"opengl",1);
        if(!model.prefs.shared.root.empty() && model.prefs.shared.profile!=".off")
            setenv("PEEL_MOD_DIR",(model.prefs.shared.root+"peel").c_str(),1);
    } else {
        if(model.session.restoreMode>=0 &&
           setenv("PEEL_RESTORE_MODE",std::to_string(model.session.restoreMode).c_str(),1))
            throw std::runtime_error("Could not select saved scale mode");
        if(SessionTools::enabled(model.prefs))setenv("PEEL_QUICK_SAVE","1",1);
        if(model.session.autoLoad)setenv("PEEL_AUTO_RESUME",model.session.load?"load":"fallback",1);
        if(model.session.rescueLoad)setenv("PEEL_QUICK_LOAD","rescue",1);
        else if(model.session.load)setenv("PEEL_QUICK_LOAD","1",1);
    }
    unsetenv("PEEL_LAB_CONTEXT");unsetenv("PEEL_LEARN_CONTEXT");
    unsetenv("PEEL_GAME_HALF");
    unsetenv("PEEL_GAME_CPU_GS");
    unsetenv("PEEL_GAME_LOOKAHEAD");
    unsetenv("PEEL_GAME_PRESET");
    unsetenv("PEEL_MII_REGISTER");
    try {
        // The player makes the first Mii there.
        if(Catalog::isMaker(chosen.file))setenv("PEEL_MII_REGISTER","0",1);
        peel::ConsoleInfo::apply();
        model.prefs.prepare(chosen.file);
        if(model.prefs.gameLookahead)setenv("PEEL_GAME_LOOKAHEAD","1",1);
        if(!model.prefs.preset.empty())setenv("PEEL_GAME_PRESET",peel::presetText(model.prefs.preset).c_str(),1);
        if(model.prefs.gameHalf)setenv("PEEL_GAME_HALF","1",1);
        if(model.prefs.gameCpuGeometry)setenv("PEEL_GAME_CPU_GS","1",1);
        auto ctx=peel::lab::context(model.prefs,chosen.file);
        if (!model.session.retry && !ctx.empty() &&
            (model.session.restoreMode<0 || model.session.restoreMode==SessionTools::currentMode(model.prefs))) {
            setenv("PEEL_LAB_CONTEXT",ctx.c_str(),1);
            auto learning=peel::lab::context(model.prefs,chosen.file,true);
            if(!learning.empty())setenv("PEEL_LEARN_CONTEXT",learning.c_str(),1);
        }
    } catch (...) { /* Optional display tests must not prevent launching a title. */ }
    unsetenv("PEEL_RESUME_SLOT");
    if (model.resume>=0 && setenv("PEEL_RESUME_SLOT",std::to_string(model.resume+1).c_str(),1))
        throw std::runtime_error("Cannot select save slot");
    if(model.session.retry==3) {
        auto previous=model.prefs;
        previous.game=model.session.recovered;
        peel::plugin::prepare(previous,false);
    }else peel::plugin::prepare(model.prefs,model.session.retry!=0);
    unsetenv("PEEL_BACKUP_TITLE");
    if(model.prefs.shared.titleId.size()==16)
        setenv("PEEL_BACKUP_TITLE",model.prefs.shared.titleId.c_str(),1);
    model.markLaunch();
    // Rewrite the built-in cheat block for this launch. Errors never block the game.
    try {
        uint64_t title=0;
        banana::readProductCode(chosen.file,&title);
        char tid[17];snprintf(tid,sizeof tid,"%016llX",(unsigned long long)title);
        if(title) peel::cheats::syncBeforeLaunch(tid,model.prefs.builtinCheats(),model.session.retry!=0);
    } catch (...) {fprintf(stderr,"Built-in cheat sync skipped\n");}
    return {chosen.file,std::to_string(model.tab),model.keys[model.index()],model.query};
}

#ifdef PEEL_LIBRARY_TEST_HEADER
#include PEEL_LIBRARY_TEST_HEADER
#endif
int main(int argc, char** argv) try {
#ifdef PEEL_LIBRARY_TEST_HEADER
    if (int result=platform_library_test(argc,argv); result>=0) return result;
#endif
    // The 0.1.4 updater only restores execute bits for files it already knows.
    // This also runs in the candidate directory before the first switch.
    const char* helper="runtime/peel-cia";
    struct stat st{};
    if (lstat(helper,&st)==0 && S_ISREG(st.st_mode) && access(helper,X_OK)!=0)
        (void)chmod(helper,0755);
    if (argc==2 && string(argv[1])=="--update-test") {
        if (access(helper,X_OK)!=0) return 1;
        View probe(640,480,peel::EN);
        return ReleaseNotes::installed(Updates::release(".")).items.empty() || !fs::exists("runtime/peel");
    }
    const bool starting=argc==3 && string(argv[1])=="--start";
    auto unprepared=[&] {
        setenv("PEEL_DIRECT","1",1);
        execl("/bin/sh","sh","./run-peel",argv[2],(char*)nullptr);
        perror("run-peel");
        return 1;
    };
    Launch chosen;
    try {
        chosen=choose(argc,argv);
    } catch (const std::exception& e) {
        if(!starting) throw;
        fprintf(stderr,"Peel library: %s\n",e.what());
        return unprepared();
    }
    auto [file,tab,id,query] = chosen;
    if(tab=="unknown") return unprepared();
    if(starting) setenv("PEEL_FROM_MENU","1",1);
    if(tab=="retitle"){
        execl("./library","./library","--return",query.c_str(),id.c_str(),"",(char*)nullptr);
        throw std::runtime_error("Could not reload the library");
    }
    if (tab=="reconnect") {
        execl("./library","./library","--return","0",id.c_str(),query.c_str(),(char*)nullptr);
        throw std::runtime_error("Could not restart the library");
    }
    if (tab=="restart") {
        if (chdir(PEEL_APP_ROOT)==0)
            execl("./library","./library","--updated",(char*)nullptr);
        perror("Update restart");
        return 1;
    }
    if (file.empty()) return 0;
    fprintf(stderr, "Launching %s\n", file.c_str());
    execl("/bin/sh", "sh", "./play.sh", file.c_str(), tab.c_str(), id.c_str(), query.c_str(), (char*)nullptr);
    perror("play.sh");
    return 1;
} catch (const std::exception& e) {
    fprintf(stderr, "Peel library: %s\n", e.what());
    return 1;
}
