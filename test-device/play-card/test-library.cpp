// SPDX-License-Identifier: GPL-3.0-or-later
#define main library_main
#include "library.cpp"
#undef main
#include <cassert>
#include "test-lab.h"
int main() {
    vector<Item> games={{"Demo.3dsx","Peel Demo","SD 1  /  Demo.3dsx"},
                        {"Other.3dsx","Other","SD 2  /  Demo.3dsx"}};
    Catalog m(games);
    assert(!m.cardOpen);
    {
        Catalog menu(games);
        menu.key(Key::X); menu.key(Key::R); menu.key(Key::R);
        assert(menu.editing && menu.prefs.section()==2);
        menu.key(Key::START);
        auto& u=menu.updates;
        assert(u.open && u.startup && u.previews);
        menu.key(Key::DOWN); menu.key(Key::A);
        assert(!u.startup && !Updates{}.startup);
        menu.key(Key::A);
        u.current="v0.1.4-dev"; u.previous="v0.1.3";
        u.message("available v0.1.4 36305235 testdigest");
        menu.tap(215,285); assert(u.confirm && u.row==3 && u.worker<0);
        menu.key(Key::B); assert(!u.confirm && u.open);
        menu.tap(215,345); assert(u.confirm && u.row==4);
        menu.key(Key::UP); assert(!u.confirm && u.row==3);
        for (auto lang:{"ko","en","zh-cn","zh-hant"}) {
            auto words=language(lang);
            for (int w:{640,1024}) {
                View v(w,w*3/4,words.lang);
                v.software(words,u);
                if (w==640) for (int i=0;i<2;++i) {
                    std::ofstream f("update-"+string(lang)+std::to_string(i)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[i].data()),640*480*4);
                }
            }
        }
        menu.key(Key::B); assert(!u.open && menu.editing);
        menu.tap(310,440); assert(u.open);
        u.message("progress 43"); menu.key(Key::B);
        assert(u.open && u.busy() && u.percent==43);
        u.message("error invalid"); assert(!u.busy() && u.error=="invalid");
        menu.tap(96,428); assert(!u.open);
        puts("PASS Update settings, confirmation, cancel, toggle, touch and progress lock");
    }
    auto path=m.prefs.path;
    card_record rec{};
    assert(card_read(path.replace_extension(".play").c_str(),&rec));
    assert(rec.seconds==3629 && rec.last==29 && rec.sessions==2);
    assert(m.prefs.index(0,true)==2 && m.prefs.index(1,true)==1);
    assert(m.prefs.game.at("untouched")=="value" && !m.prefs.game.count("peel_fps"));
    auto pic=pngFile(path.replace_extension(".pin.png"));
    assert(pic.w==400 && pic.h==480 && pic.px[0]==32 && pic.px[240*400*4]==112);
    assert(pic.px[4*(400*240+40)+1]==40);
    {
        auto labels=language("ko");
        View v(640,480,labels.lang);
        v.settings(labels,games[0],m.prefs,false);
        m.prefs.move(1);
        v.settings(labels,games[0],m.prefs,false);
        assert(v.nextTick);
        banana::Damage dirty[2]{};
        v.animate(v.motion.start+160,dirty);
        assert(!v.nextTick && !dirty[1].empty());
        std::ofstream f("settings-ko.rgb",std::ios::binary);
        f.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        m.prefs.move(-1);
    }
    m.key(Key::X);
    assert(m.editing);
    m.key(Key::Y);
    assert(m.prefs.local);
    auto saved=m.prefs.game;
    m.tap(474,440); m.tap(580,470); m.tap(618,440); m.tap(165,440);
    assert(m.editing && m.prefs.game==saved);
    m.tap(164,424);
    assert(!m.editing);
    m.prefs.local=false;
    puts("PASS settings touch boundaries and no reset outside the keycap button");
    Feedback open(m);
    m.tap(331,146);
    assert(m.cardOpen && open.after(m)==peel::Cue::Select);
    auto words=language("ko");
    Item probe{};
    for (int w:{640,1024}) {
        View v(w,w*3/4,words.lang);
        v.render(words,probe,m);
        assert(v.panels[0][w*(v.px(49))]>>16==32);
        assert(v.panels[1][w*v.px(100)+v.px(51)]>>16==112);
        if (w==640) {
            std::ofstream f("library-ko.rgb",std::ios::binary);
            f.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        }
        m.key(Key::R);
        assert(m.index()==1 && m.prefs.index(0,true)==1);
        auto other=m.prefs.path;
        assert(!fs::exists(other.replace_extension(".play")));
        v.render(words,probe,m);
        m.key(Key::L);
    }
    test_lab(m);
    Feedback back(m);
    m.key(Key::B);
    assert(!m.cardOpen && !m.launch && back.after(m)==peel::Cue::Back);
    m.key(Key::MENU);
    assert(m.cardOpen);
    m.key(Key::MENU);
    assert(!m.cardOpen);
    m.tap(61,135);
    m.tap(304,426);
    assert(m.launch);
    vector<Item> empty;
    Catalog blank(empty);
    blank.tap(331,146);
    assert(!blank.cardOpen);
    puts("PASS library round trip, per-game isolation, PNG orientation, play totals, card controls");
}
