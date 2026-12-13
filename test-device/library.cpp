// The picker owns both panels only until a selection is made. Launching Peel
// replaces this process so the library, fonts and panel buffers leave RAM.
#include "src/input.h"
#include "src/kms.h"
#include "rnds/RndsRaster.h"
#include <algorithm>
#include <ctime>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <png.h>
#include <poll.h>
#include <stdexcept>
#include <strings.h>
#include <unistd.h>

namespace fs = std::filesystem;
using std::string;
using std::vector;
using banana::Key;
using banana::InputEvent;
#include "settings.h"
#include "sound.h"

struct Item {
    fs::path file;
    string title, source;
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
        for (auto e : {".3ds", ".cci", ".cxi", ".3dsx", ".zcci"}) {
            if (strcasecmp(ext.c_str(), e)) continue;
            games.push_back({p, p.stem(), card + "  /  " + p.lexically_relative(root).string()});
            break;
        }
    }
}

static vector<Item> library() {
    vector<Item> items;
    const fs::path main = "/data/roms";
    scan(items, main / "3ds", "SD 1");
    std::ifstream sd("/run/banana/sd2/roms");
    string second;
    std::error_code ec;
    if (std::getline(sd, second) && fs::path(second).is_absolute() && !fs::equivalent(main, second, ec))
        scan(items, fs::path(second) / "3ds", "SD 2");
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        int cmp = strcasecmp(a.title.c_str(), b.title.c_str());
        return cmp ? cmp < 0 : a.file < b.file;
    });

    return items;
}

#include "catalog.h"
#include "artwork.h"
#include "view.h"

static string env(const char* name, const char* fallback) {
    const char* value = getenv(name);
    return value && *value ? value : fallback;
}

struct Launch {
    fs::path file;
    string tab, id, query;
};

// Compare visible state once per key or completed gesture, including touch shortcuts.
struct Feedback {
    int tab, cursor, row, letter, revision;
    bool lab, confirmed;
    int labPage;
    bool updating; int updateRevision;
    bool editing, searching, local, favorite, card;
    string query, value;
    explicit Feedback(const Catalog& m)
        : tab(m.tab), cursor(m.cursor), row(m.prefs.row), letter(m.search.cursor), revision(m.lab.revision), lab(m.lab.open), confirmed(m.lab.confirm), labPage(m.lab.page), updating(m.updates.open), updateRevision(m.updates.revision),
          editing(m.editing), searching(m.searching), local(m.prefs.local),
          favorite(m.star(m.index())), card(m.cardOpen), query(m.query), value(m.prefs.value(row,peel::EN)) {}
    peel::Cue after(const Catalog& m) const {
        using peel::Cue;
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
        if (cursor!=m.cursor || tab!=m.tab || row!=m.prefs.row || letter!=m.search.cursor) return Cue::Move;
        if (editing && m.prefs.failed) return Cue::Unavailable;
        return value!=m.prefs.value(row,peel::EN) ? Cue::Saved : Cue::Silent;
    }
};

static Launch choose(int argc, char** argv) {
    auto items = library();
    Catalog model(items);
    const auto sounds=model.prefs.system.find("sounds");
    peel::MenuAudio audio(sounds==model.prefs.system.end() || sounds->second!="off");
    auto locale=model.prefs.interfaceLanguage();
    auto words=language(locale);
    Item probe{fs::absolute("probe.3dsx"), words.test, words.bundled};
    if (argc==5 && string(argv[1])=="--return")
        model.restore(std::atoi(argv[2]),argv[3],argv[4]);
    auto& updates=model.updates;
    if (updates.startup && argc==1) updates.start("check");
    banana::Display display;
    string error;
    if (!display.open(env("BANANA_TOP", "DSI-2"), error)) throw std::runtime_error(error);
    View view(display.width(), display.height(), words.lang);
    banana::Input input;
    auto open = [&] { input.open(env("BANANA_TOUCH", "fe5e0000.i2c"), view.w, view.h); };
    open();
    int downX=-1, downY=-1;
    bool redraw=true, acknowledge=argc==2 && string(argv[1])=="--updated";
    time_t minute=0;
    while (!model.launch && !model.back && updates.state!=Updates::Restart) {
        if (!model.editing && time(nullptr)/60!=minute) redraw=true;
        if (redraw && !display.flipPending()) {
            minute=time(nullptr)/60;
            auto next=model.prefs.interfaceLanguage();
            if (locale!=next) {
                locale=next;
                words=language(locale);
                view.setLanguage(words.lang);
                probe.title=words.test;
                probe.source=words.bundled;
            }
            if (updates.open) {
                view.software(words,updates);
            } else if (model.editing) {
                auto& prefs=model.prefs;
                view.settings(words, model.empty()?probe:items[model.index()], prefs, model.empty());
                auto& o = peel::options[prefs.row];
                fprintf(stderr, "Settings %s %s=%s%s\n", (prefs.row==peel::modRow || (prefs.row<peel::graphicsRow && prefs.local)) ? "game" : "global",
                    o.key.c_str(), prefs.row==peel::modRow ? prefs.shared.profile.c_str() : o.choices[prefs.index(prefs.row,prefs.local)].value.c_str(),
                    prefs.failed ? " save failed" : "");
            } else {
                view.render(words,probe,model);
                fprintf(stderr, "Library: %d games, selected %d, tab %d, visible %zu\n",
                    int(items.size()), model.cursor+1, model.tab, model.visible.size());
            }
            const uint32_t* screens[] = {view.panels[0].data(), view.panels[1].data()};
            banana::Damage full{0,0,view.w,view.h};
            banana::Damage damage[] = {full,full};
            if (!display.present(screens, damage)) throw std::runtime_error("Display update failed");
            if (acknowledge) {
                unlink("/data/peel/updates/pending");
                acknowledge=false;
            }
            redraw = false;
        }
        if(!redraw && !display.flipPending() && view.nextTick && View::ticks()>=view.nextTick) {
            banana::Damage damage[2]{};
            view.animate(View::ticks(),damage);
            const uint32_t* screens[]={view.panels[0].data(),view.panels[1].data()};
            if ((!damage[0].empty() || !damage[1].empty()) && !display.present(screens,damage))
                throw std::runtime_error("Title update failed");
        }
        int fds[32];
        int n = input.fds(fds, 32);
        pollfd events[34] = {{display.pollFd(), POLLIN, 0}};
        for (int i=0; i<n; ++i) events[i+1] = {fds[i], POLLIN, 0};
        int timeout=model.editing?-1:int((60-time(nullptr)%60)*1000);
        if(view.nextTick && !display.flipPending())
            timeout=std::min(timeout,std::max(0,int(view.nextTick-View::ticks())));
        events[n+1]={updates.fd,POLLIN,0};
        if (poll(events, n+2, timeout) < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("Input polling failed");
        }
        if (events[0].revents & POLLIN) display.handleEvents();
        if (events[n+1].revents) {
            updates.drain();
            redraw=true;
        }
        for (int i=0; i<n; ++i) {
            if (!events[i+1].revents) continue;
            input.read(fds[i], [&](const InputEvent& e) {
                if (model.launch || model.back) return;
                if (e.type==InputEvent::PRESS) {
                    downX=-1;
                    Feedback before(model);
                    model.key(e.key);
                    audio.play(before.after(model));
                    redraw=true;
                } else if (e.screen==1) {
                    int x=int(e.x/view.scale), y=int(e.y/view.scale);
                    if (e.type==InputEvent::TOUCH_DOWN) { downX=x; downY=y; }
                    if (e.type==InputEvent::TOUCH_UP && downX>=0) {
                        Feedback before(model);
                        if (abs(x-downX)<16 && abs(y-downY)<16) model.tap(downX,downY);
                        else if (!model.editing && !model.searching && !model.lab.open && abs(x-downX)>72 && abs(y-downY)<60)
                            model.key(x<downX?Key::RIGHT:Key::LEFT);
                        audio.play(before.after(model));
                        downX=-1;
                        redraw=true;
                    }
                }
            });
        }
        if (input.rescanDue()) open();
    }
    if (updates.state==Updates::Restart) return {{},"restart",{},{}};
    if (model.back) return {};
    const Item& chosen=model.empty()?probe:items[model.index()];
    if (!fs::is_regular_file(chosen.file)) throw std::runtime_error("Game no longer available");
    if (setenv("PEEL_GAME_SETTINGS",model.prefs.path.c_str(),1)!=0)
        throw std::runtime_error("Could not select game profile");
    unsetenv("PEEL_LAB_CONTEXT");
    try {
        model.prefs.prepare(chosen.file);
        auto ctx=peel::lab::context(model.prefs,chosen.file);
        if (!ctx.empty()) setenv("PEEL_LAB_CONTEXT",ctx.c_str(),1);
    } catch (...) { /* Optional display tests must not prevent launching a title. */ }
    model.markLaunch();
    return {chosen.file,std::to_string(model.tab),model.empty()?"":model.keys[model.index()],model.query};
}

int main(int argc, char** argv) try {
    if (argc==2 && string(argv[1])=="--update-test") {
        View probe(640,480,peel::EN);
        return Updates::release(".").empty() || !fs::exists("runtime/peel");
    }
    auto [file,tab,id,query] = choose(argc,argv);
    if (tab=="restart") {
        if (chdir("/data/store/apps/peel3ds")==0)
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
