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
        Catalog ui(games);
        ui.welcome=true;
        ui.key(Key::A);
        assert(!ui.welcome && !ui.launch);
        ui.key(Key::X); ui.key(Key::START);
        assert(ui.cardOpen && ui.lab.open && ui.lab.page==3);
        ui.key(Key::B); ui.key(Key::B);
        ui.updates.message("available v0.1.6 123 test");
        ui.tap(520,448);
        assert(ui.updates.open && !ui.launch);
        ui.key(Key::B);
        ui.slots.latest=4;
        ui.slots.item[4].bytes=1;
        ui.key(Key::START);
        assert(!ui.launch && ui.resume==4);
        ui.key(Key::RIGHT); ui.key(Key::A);
        assert(ui.resume==0 && !ui.launch);
        ui.key(Key::B);
        assert(ui.resume<0);
        ui.tap(495,372);
        assert(ui.resume==4);
        ui.tap(447,427);
        assert(ui.launch && ui.resume==4);
    }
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
    m.tap(507,440); m.tap(580,470); m.tap(618,440); m.tap(132,440);
    assert(m.editing && m.prefs.game==saved);
    m.tap(131,424);
    assert(!m.editing);
    m.prefs.local=false;
    {
        auto& p=m.prefs;
        p.row=peel::themeRow;
        assert(!p.light() && p.pitch()==51);
        m.editing=true;
        m.tap(530,136);
        assert(p.row==peel::themeRow && p.light() && peel::Preferences().light());
        for (auto lang:{"en","ko","zh-cn","zh-hant"}) for(int w:{640,1024}) {
            auto l=language(lang);
            View v(w,w*3/4,l.lang);
            v.light=p.light();
            v.settings(l,games[0],p,false);
            assert(v.panels[0][0]==v.ui(ink) && v.ui(ink)!=ink);
            if (w==640) for (int s=0;s<2;++s) {
                std::ofstream f(string("light-")+lang+std::to_string(s)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[s].data()),w*w*3);
            }
        }
        m.tap(316,444); m.tap(323,444); m.tap(500,444); m.tap(507,444);
        assert(!m.credits && !m.updates.open && p.light());
        m.tap(410,444);
        assert(m.credits && !m.updates.open);
        m.key(Key::A); assert(!m.launch && m.credits);
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) {
            auto l=language(lang);
            View credits(640,480,l.lang);
            credits.light=true;
            credits.showCredits(l,"v0.1.5-dev");
            for(int i=0;i<2;i++) {
                std::ofstream f(string("credits-")+lang+std::to_string(i)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(credits.panels[i].data()),640*480*4);
            }
        }
        m.tap(245,448); assert(!m.credits && m.editing);
        m.key(Key::SELECT); assert(m.credits);
        m.key(Key::B); assert(!m.credits && m.editing);
        puts("PASS Credits navigation, touch and back");
        m.tap(180,392);
        assert(p.row==peel::sections[3]-1);
        p.row=peel::themeRow; p.toggleScope();
        assert(p.row==peel::themeRow+1 && p.pitch()==60);
        p.toggleScope(); p.row=peel::themeRow; p.change(0);
        assert(!p.light() && !peel::Preferences().light());
        for (int section=0;section<5;section++) {
            p.row=p.first(section);
            m.tap(320,30); assert(p.section()==(section+1)%5);
            m.tap(319,30); assert(p.section()==section);
            for (auto tag:{"ko","en"}) {
                auto words=language(tag);
                View view(640,480,words.lang);
                view.settings(words,games[0],p,false);
                std::ofstream screen(string("tab-")+tag+std::to_string(section)+".rgb",std::ios::binary);
                screen.write(reinterpret_cast<char*>(view.panels[1].data()),640*480*4);
            }
            m.tap(131,440); assert(!m.editing);
            m.editing=true;
        }
        puts("PASS settings tab order, centered pager and consistent footer touch bounds");
        m.editing=false; p.row=0;
    }
    puts("PASS light theme, global scope, touch, persistence and reset");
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
    {
        View light(640,480,words.lang);
        light.light=true;
        light.render(words,probe,m);
        assert(light.panels[0][640*49]>>16==32);
        assert(light.panels[1][640*100+51]>>16==112);
        Catalog example(games);
        light.render(words,probe,example);
        for(int i=0;i<2;++i) {
            std::ofstream f("library-light"+std::to_string(i)+".rgb",std::ios::binary);
            f.write(reinterpret_cast<char*>(light.panels[i].data()),640*480*4);
        }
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
    {
        // Test installed base-title discovery with synthetic TMD and NCCH headers.
        auto root=fs::canonical(".")/"installed";
        auto folder=root/"00123400/content";
        fs::create_directories(folder);
        uint8_t ncch[512]={}, tmd[0x140+0x9c4+48]={};
        memcpy(ncch+0x100,"NCCH",4);
        uint64_t id=0x0004000000123400ULL;
        memcpy(ncch+0x118,&id,8);
        tmd[1]=1;tmd[3]=4;tmd[0x140+0x9f]=1;
        for(int i=0;i<8;i++) tmd[0x140+0x4c+i]=id>>(56-i*8);
        tmd[0x140+0x9c4+3]=0x55;
        std::ofstream(folder/"00000055.app",std::ios::binary).write((char*)ncch,sizeof ncch);
        std::ofstream(folder/"00000002.app",std::ios::binary).write((char*)ncch,sizeof ncch);
        std::ofstream(folder/"00000001.tmd",std::ios::binary).write((char*)tmd,sizeof tmd);
        vector<Item> installed;installedGames(installed,root);
        assert(installed.size()==1 && installed[0].file.filename()=="00000055.app");
        tmd[0x140+0x4c+7]=0xff;
        std::ofstream(folder/"00000001.tmd",std::ios::binary).write((char*)tmd,sizeof tmd);
        installed.clear();installedGames(installed,root);assert(installed.empty());
        std::ofstream("Vault.3dsx",std::ios::binary)<<"test";
        vector<Item> demo={{"Vault.3dsx","Vault","SD 1  /  Vault.3dsx"}};
        Catalog x(demo);
        auto wait=[&] {
            while(x.tools.busy()) {
                pollfd e{x.tools.fd,POLLIN,0};
                assert(poll(&e,1,10000)>0);
                x.tools.drain();
            }
        };
        assert(x.prefs.index(peel::stickRow,true)==2);
        x.key(Key::MENU);x.key(Key::UP);
        assert(x.tools.open && x.tools.page==0);
        x.key(Key::A);x.key(Key::B);assert(!x.tools.armed && !LibraryTools::preset(x.prefs));
        x.key(Key::A);x.key(Key::A);assert(LibraryTools::preset(x.prefs));
        x.prefs.local=true;x.prefs.row=0;x.prefs.change(1);
        x.key(Key::A);x.key(Key::A);
        assert(!LibraryTools::preset(x.prefs) && x.prefs.index(0,true)==2);
        x.key(Key::DOWN);x.key(Key::A);x.key(Key::A);
        assert(x.prefs.index(peel::stickRow,true)==0);
        // Reach the cheat editor through the third row, using a disposable Title ID.
        std::ofstream("Test.cxi",std::ios::binary).write((char*)ncch,sizeof ncch);
        Item game{"Test.cxi","Test","SD 1  /  Test.cxi"};
        auto prior=x.tools;
        x.tools.show(&game,x.slots);wait();
        assert(x.tools.id=="0004000000123400" && x.tools.canCheat());
        x.key(Key::DOWN);
        x.key(Key::DOWN); x.key(Key::A);wait();
        assert(x.tools.cheatList() && !x.tools.cheatTotal && !x.tools.cheatPath.empty());
        auto codeFile=fs::path(x.tools.cheatPath);
        assert(codeFile.filename()=="0004000000123400.txt");
        x.key(Key::B);
        {
            std::ofstream codes(codeFile);
            for(auto title:{"Wide view","Extra lives","Skip intro","Custom colors","Night mode"})
                codes<<"["<<title<<"]\n00000000 00000000\n";
        }
        x.tap(100,230);wait();
        assert(x.tools.cheatRows()==4 && x.tools.cheatTotal==5 && !x.tools.cheatEnabled);
        x.key(Key::A);wait();
        assert(x.tools.cheatEnabled==1 && x.tools.entries[0].enabled);
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
            auto l=language(lang);
            View v(width,width*3/4,l.lang);
            auto actual=x.tools.cheatPath;
            x.tools.cheatPath=actual.substr(actual.find("/data/peel/save/"));
            v.render(l,probe,x);
            x.tools.cheatPath=actual;
            if(width==640) for(int s=0;s<2;++s) {
                std::ofstream f("cheats"+string(lang)+std::to_string(s)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[s].data()),640*480*4);
            }
        }
        x.tap(578,38);wait();
        assert(x.tools.offset==4 && x.tools.cheatRows()==1);
        x.tap(118,110);wait();assert(x.tools.cheatEnabled==2);
        x.key(Key::Y);x.key(Key::B);assert(!x.tools.armed && x.tools.cheatEnabled==2);
        x.key(Key::Y);x.key(Key::Y);wait();assert(!x.tools.cheatEnabled);
        x.key(Key::DOWN);wait();assert(x.tools.offset==0 && x.tools.row==0);
        std::ofstream(codeFile,std::ios::app)<<"*external edit\n";
        x.key(Key::A);wait();assert(x.tools.reason=="changed");
        x.key(Key::B);assert(x.tools.page==0);
        x.tools=prior;
        puts("PASS per-title cheat selection, pagination, touch, cancel, all off, stale file guard");

        x.key(Key::R);wait();
        assert(x.tools.slot==1 && x.tools.page==1 && !x.tools.present && x.tools.notice.empty());
        x.key(Key::DOWN);x.key(Key::A);assert(!x.tools.armed);
        auto stateFile=fs::path(x.slots.item[0].path);
        std::ofstream(stateFile)<<"save";
        x.key(Key::UP);x.key(Key::RIGHT);wait();x.key(Key::LEFT);wait();
        assert(x.tools.present);
        x.key(Key::UP);x.key(Key::A);x.key(Key::B);
        assert(!x.tools.armed && fs::exists(stateFile));
        x.key(Key::A);x.key(Key::A);wait();
        assert(!fs::exists(stateFile) && x.tools.notice=="ok");
        x.key(Key::UP);x.key(Key::A);x.key(Key::A);wait();
        assert(fs::exists(stateFile) && x.tools.present);
        x.tap(570,35);assert(x.tools.page==2);
        x.key(Key::A);wait();assert(x.tools.notice=="exported" && x.tools.qr.size()>=441);
        for(int w:{640,1024}) {
            View v(w,w*3/4,words.lang);
            v.render(words,probe,x);
            for(int s=0;s<2;++s) {
                std::ofstream f("qr"+std::to_string(w)+"-"+std::to_string(s)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[s].data()),w*w*3);
            }
        }
        x.key(Key::B);assert(x.tools.open && x.tools.qr.empty());
        x.tap(240,230);assert(x.tools.armed && !x.tools.busy());
        x.tap(500,445);wait();assert(x.tools.notice=="dsp-new" && !x.tools.restart);
        x.key(Key::A);x.key(Key::A);wait();assert(x.tools.notice=="dsp-ready");
        x.key(Key::DOWN);x.key(Key::A);
        auto &cal=x.tools.cal;
        assert(cal.active && !cal.connected);
        x.key(Key::A);assert(!cal.measuring);
        input_absinfo pair[2]{};
        for(auto &axis:pair) {axis.minimum=-1800;axis.maximum=1800;}
        auto moveStick=[&](int a,int b){pair[0].value=a;pair[1].value=b;cal.sample(pair);};
        moveStick(0,1450);x.key(Key::A);assert(!cal.measuring);
        moveStick(0,-12);x.key(Key::A);assert(cal.measuring);
        moveStick(-1700,0);moveStick(1670,0);moveStick(0,-1750);moveStick(0,620);
        moveStick(0,0);x.key(Key::A);assert(cal.active && !cal.complete());
        moveStick(0,1450);x.key(Key::A);assert(cal.active && cal.complete());
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) {
            auto l=language(lang);
            View v(640,480,l.lang);v.render(l,probe,x);
            std::ofstream screen(string("stick-")+lang+".rgb",std::ios::binary);
            screen.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        }
        moveStick(0,-12);x.tap(486,440);
        assert(!cal.active && x.tools.notice=="calibrated");
        stick_axis axes[2]={{-1800,1800,0,0,0},{-1800,1800,0,0,0}};
        assert(stick_load(PEEL_STICK_PATH,axes));
        assert(stick_scale(axes[1],1450,0)<27000 && stick_scale(axes[1],1450,1)==32767);
        assert(stick_scale(axes[1],1420,1)==32767 && stick_scale(axes[1],-1750,1)==-32767);
        assert(stick_scale(axes[1],-12,1)==0 && stick_scale(axes[1],720,1)>16000);
        assert(stick_scale(axes[0],-1700,1)==-32767 && stick_scale(axes[0],1670,1)==32767);
        axes[1].min=-32768;assert(!stick_load(PEEL_STICK_PATH,axes));
        x.key(Key::A);moveStick(0,0);assert(cal.saved);
        x.key(Key::A);x.key(Key::B);assert(!cal.active && fs::exists(PEEL_STICK_PATH));
        x.key(Key::A);x.tap(266,445);x.key(Key::B);assert(cal.active && !cal.reset);
        x.key(Key::X);x.key(Key::A);assert(!cal.active && !fs::exists(PEEL_STICK_PATH));
        axes[1].min=-1800;
        std::ofstream(PEEL_STICK_PATH)<<"x = -1800 1800 0 -1650 1650\ny = -1800 1800 0 -1760 0\n";
        assert(!stick_load(PEEL_STICK_PATH,axes));fs::remove(PEEL_STICK_PATH);
        puts("PASS DSP install, calibration, preview, reset, asymmetric travel and range checks");
        x.key(Key::B);x.key(Key::B);x.key(Key::X);x.key(Key::L);x.key(Key::L);
        x.key(Key::START);assert(x.tools.open && !x.editing);
        for(int page=0;page<3;++page) {
            for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
                auto l=language(lang);
                View v(width,width*3/4,l.lang);
                v.render(l,probe,x);
                if(width==640) for(int s=0;s<2;++s) {
                    std::ofstream f("tool"+std::to_string(page)+lang+std::to_string(s)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[s].data()),640*480*4);
                }
            }
            x.key(Key::R);wait();
        }
        vector<Item> packs={{"bad.CIA","Bad package","SD 1  /  bad.CIA"}};
        Catalog c(packs);c.key(Key::A);
        assert(c.tools.open && c.tools.package && c.tools.busy() && !c.launch);
        c.key(Key::START);c.key(Key::B);assert(!c.launch && c.tools.open);
        while(c.tools.busy()){
            pollfd e{c.tools.fd,POLLIN,0};
            assert(poll(&e,1,10000)>0);c.tools.drain();
        }
        assert(c.tools.notice=="error");
        c.key(Key::A);c.key(Key::A);assert(!c.launch && !c.tools.armed);
        c.tools.notice.clear();
        c.tools.gate="ready";
        c.tools.kind="game";
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
            auto l=language(lang);
            View v(width,width*3/4,l.lang);
            for(bool armed:{false,true}) {
                c.tools.armed=armed;
                v.render(l,probe,c);
                if(!armed && width==640) {
                    std::ofstream f("install-"+std::string(lang)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
                }
            }
        }
        blank.editing=true;blank.prefs.row=blank.prefs.first(3);
        blank.tap(410,444);assert(blank.tools.cal.active && !blank.editing);
        blank.key(Key::B);blank.key(Key::B);
        blank.key(Key::MENU);assert(blank.tools.page==2);
        blank.key(Key::DOWN);blank.key(Key::A);blank.key(Key::A);
        assert(blank.tools.restart && !blank.launch);
        puts("PASS tools, reversible profiles, pointer, saves, diagnostics, reconnect, CIA guard");
    }
    puts("PASS library round trip, per-game isolation, PNG orientation, play totals, card controls");
}
