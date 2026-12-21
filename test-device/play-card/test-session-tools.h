// SPDX-License-Identifier: GPL-3.0-or-later
static void test_session_tools() {
    using S=SessionTools;
    vector<Item> games={{"Session.3dsx","Session test","Session sample"}};
    std::ofstream(games[0].file)<<"sample";
    Catalog m(games);
    auto capture=[&](string name,const Catalog& shown) {
        for(auto lang:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
            auto words=language(lang);
            View view(w,w*3/4,words.lang);
            view.render(words,shown);
            if(name=="card") {
                checkInkCenter(view,1,24,12,155,50);
                checkInkCenter(view,1,510,12,100,50);
            }
            if(w==640 && words.lang==peel::KO)for(int j=0;j<2;j++) {
                std::ofstream out("session-"+name+std::to_string(j)+".rgb",std::ios::binary);
                out.write(reinterpret_cast<char*>(view.panels[j].data()),w*w*3);
            }
        }
    };
    auto& p=m.prefs;auto& s=m.session;
    {
        using namespace peel::plugin;
        auto base=fs::absolute("plugin-fixture");
        p.shared.titleId="0004000000001234";
        p.shared.root=(base/"Azahar/load/mods"/p.shared.titleId).string()+"/";
        auto dir=directory(p);
        assert(dir==base/"Azahar/sdmc/luma/plugins"/p.shared.titleId);
        fs::create_directories(dir);
        std::ofstream(dir/"Good plugin.3gx")<<"test";
        fs::create_symlink(dir/"Good plugin.3gx",dir/"bad.3gx");
        assert(scan(dir).size()==2 && !safe(dir,"../bad.3gx"));
        m.editing=true;m.openMods();assert(m.mods.active);
        m.modKey(Key::X);assert(m.mods.plugin && m.mods.names.size()==2);
        m.modKey(Key::DOWN);capture("plugin",m);m.modKey(Key::A);
        prepare(p,false);assert(getenv("PEEL_PLUGIN_PATH") && selected(p)=="Good plugin.3gx");
        prepare(p,true);assert(!getenv("PEEL_PLUGIN_PATH"));
        fs::remove(dir/"Good plugin.3gx");prepare(p,false);assert(getenv("PEEL_PLUGIN_MISSING"));
        m.openMods();m.modKey(Key::X);m.modKey(Key::A);prepare(p,false);
        assert(selected(p)==".off" && !getenv("PEEL_PLUGIN_MISSING"));
        m.editing=false;p.prepare({});
    }
    assert(peel::options[10].key=="peel_shader_cache");
    assert(!S::enabled(p));
    m.key(Key::MENU);capture("card",m);m.tap(390,31);assert(s.page==S::Desk);
    m.key(Key::A);assert(S::enabled(p));capture("desk",m);
    m.key(Key::UP);assert(s.row==4);m.key(Key::UP);assert(s.row==3);
    m.key(Key::A);assert(m.renaming);
    capture("rename",m);
    m.key(Key::START);assert(m.renaming && *keyboard_display(0)->error);
    m.key(Key::Y);assert(keyboard_display(0)->picker);
    m.key(Key::B);m.key(Key::SELECT);assert(!m.namesChanged && !m.renaming);
    m.key(Key::A);auto k=keyboard_display(0)->keys[0];
    m.tap(k.x+4,k.y+4);m.key(Key::START);
    auto key=m.keys[m.index()];
    assert(!m.renaming && m.namesChanged && peel::displayName(peel::read(peel::namesPath),key)=="1");
    m.namesChanged=false;
    m.key(Key::A);keyboard_display(0);m.tap(303,394);
    assert(m.namesChanged && peel::displayName(peel::read(peel::namesPath),key).empty());
    assert(fs::exists(games[0].file) && S::enabled(p));
    m.namesChanged=false;m.key(Key::DOWN);m.key(Key::DOWN);
    puts("PASS rename via keyboard, empty input, cancel, language, restore and profile isolation");
    auto before=p.game;before["peel_resolution"]="2";before["user"]="keep";
    assert(S::write(p,before));
    m.key(Key::DOWN);m.key(Key::A);assert(s.page==S::Cache && !s.cache.valid);
    fs::path dir="data/peel/save/Azahar/shaders/opengl";
    auto compiled=dir/"precompiled/conventional",raw=dir/"transferable";
    fs::create_directories(compiled);fs::create_directories(raw);
    string id="0004000000123400",file=id+".bin";
    auto other=compiled/"0004000000123500.bin";
    for(auto path:{compiled/file,raw/file,other,compiled/"a.bin"})std::ofstream(path)<<"cache";
    fs::create_symlink(fs::absolute(raw/file),compiled/"0004000000123600.bin");
    // The core appends option tags to the title (DiskCacheFileSuffix) and keeps a .use list.
    string tagged=id+"-hostdepth-lightbounds-blacktev-directfs3";
    vector<fs::path> real={compiled/(tagged+".bin"),compiled/(tagged+"-glessso1.bin"),compiled/(tagged+".use"),
                           compiled/(tagged+".use.new")};
    vector<fs::path> foreign={compiled/(id+"x.bin"),compiled/(id+"-Tag.bin"),compiled/(id+"1.bin"),
                              compiled/(id+"-hostdepth.txt"),compiled/("0004000000123401-hostdepth.bin")};
    for(auto path:real)std::ofstream(path)<<"cache";
    for(auto path:foreign)std::ofstream(path)<<"keep";
    std::ofstream(raw/(tagged+".bin"))<<"raw";
    s.cache.scan(id);assert(s.cache.files.size()==3+4+1+1);
    assert(TitleCache::owner(tagged+".bin")==id && TitleCache::owner(id+".bin")==id && TitleCache::owner(id+"-a.bin.tmp").empty());
    m.key(Key::A);assert(s.armed);
    m.key(Key::A);assert(s.armed && fs::exists(compiled/file));
    m.key(Key::B);assert(!s.armed && fs::exists(compiled/file));
    m.key(Key::A);std::ofstream(compiled/file)<<"changed";
    m.key(Key::X);assert(s.notice<0 && fs::exists(compiled/file));
    m.key(Key::A);m.key(Key::X);
    assert(!fs::exists(compiled/file) && fs::exists(raw/file) && fs::exists(other));
    for(auto path:real)assert(!fs::exists(path));
    for(auto path:foreign)assert(fs::exists(path));
    assert(fs::exists(raw/(tagged+".bin")));
    fs::last_write_time(other,fs::file_time_type::clock::now()-std::chrono::hours(24*91));
    s.cache.scan(id);m.key(Key::DOWN);m.key(Key::DOWN);m.key(Key::A);
    assert(s.armed);capture("cache",m);m.key(Key::X);
    assert(!fs::exists(other) && fs::exists(raw/file) && fs::exists(compiled/"a.bin"));
    for(auto path:foreign)assert(fs::exists(path));
    m.key(Key::B);assert(s.row==1 && s.count()==5);
    m.key(Key::DOWN);m.key(Key::A);assert(!s.page && m.lab.open && m.lab.page==2);
    m.key(Key::B);assert(m.cardOpen && !s.page);
    m.key(Key::DOWN);assert(s.page==S::Desk);m.key(Key::B);
    slot_info q{};slot_picture pic{};
    assert(slot_quick_info(&q,&m.slots,0));fs::create_directories(q.dir);
    std::ofstream(q.path)<<"auto";
    // A missing preview does not lock out the state; the folder carries the mode.
    m.key(Key::A);assert(!m.launch && s.page==S::Continue && s.compatible && !s.row);m.key(Key::B);
    pic.mode=0;assert(slot_picture_write(&q,&pic));
    std::ofstream(q.path)<<"auto-newer";
    m.key(Key::A);assert(!m.launch && s.page==S::Continue && s.compatible && !s.row);m.key(Key::B);
    std::ofstream(q.path)<<"auto";
    pic.mode=2;assert(slot_picture_write(&q,&pic));
    m.key(Key::A);assert(!m.launch && s.page==S::Continue && !s.compatible && s.row==1);
    m.key(Key::UP);m.key(Key::A);assert(!m.launch);m.key(Key::B);
    pic.mode=0;assert(slot_picture_write(&q,&pic));
    m.key(Key::A);assert(s.compatible && !s.row);capture("resume",m);
    m.tap(310,433);assert(m.launch && s.load && m.resume==-1);
    Catalog normal(games);normal.key(Key::A);normal.key(Key::DOWN);normal.key(Key::A);
    assert(normal.launch && !normal.session.load);
    {
        slot_info emergency{};
        assert(slot_rescue_info(&emergency,&m.slots,0));
        fs::create_directories(emergency.dir);
        std::ofstream(emergency.path)<<"recovery";
        Catalog choose(games);
        choose.key(Key::A);
        assert(choose.session.emergency && choose.session.alsoQuick && choose.session.count()==3);
        capture("rescue",choose);
        choose.key(Key::DOWN);choose.key(Key::A);
        assert(choose.launch && choose.session.load && !choose.session.rescueLoad);
        Catalog cold(games);
        cold.key(Key::A);cold.key(Key::UP);cold.key(Key::A);
        assert(cold.launch && !cold.session.load && !cold.session.rescueLoad);
        Catalog recover(games);
        recover.prefs.game.erase("peel_quick_resume");
        recover.key(Key::A);
        assert(recover.session.emergency && !recover.session.alsoQuick && recover.session.count()==2);
        recover.key(Key::B);
        assert(!recover.launch && fs::exists(emergency.path));
        recover.key(Key::A);recover.tap(310,433);
        assert(recover.launch && recover.session.rescueLoad && !recover.session.load);
        Catalog missing(games);
        missing.key(Key::A);
        fs::remove(emergency.path);
        missing.key(Key::A);assert(!missing.launch && missing.session.notice==-4);
        assert(fs::exists(q.path));
        puts("PASS emergency prompt, Quick Resume choice, normal start, cancel, missing file");
    }
    {
        Catalog restored(games);
        auto& conf=restored.prefs;
        auto& dialog=restored.session;
        auto original=conf.game;
        assert(S::remember(conf));
        assert(!dialog.compare(conf,peel::EN));
        auto legacy=S::effective(conf);
        assert(legacy.at("peel_top_min")=="1");
        legacy.erase("peel_top_min");
        assert(peel::save(S::checkpoint(conf),legacy));
        assert(!dialog.compare(conf,peel::EN));
        assert(peel::lab::changeTopMinimum(conf,1));
        assert(dialog.compare(conf,peel::EN) && dialog.changes.size()==1);
        assert(!dialog.recovered.count("peel_top_min"));
        assert(S::write(conf,original));
        assert(S::remember(conf));
        auto changed=conf.game;
        changed["peel_resolution"]=conf.index(0,true)==1?"2":"1";
        changed["unrelated"]="keep";
        assert(S::write(conf,changed));
        assert(dialog.compare(conf,peel::EN) && dialog.changes.size()==1);
        dialog.show(S::Recovery,4);restored.key(Key::A);
        assert(dialog.review && dialog.page==S::Overrides);capture("working",restored);
        restored.key(Key::A);restored.key(Key::X);
        assert(restored.launch && dialog.retry==3 && peel::read(conf.path)==changed);
        assert(peel::read(conf.path.string()+".trial")==dialog.recovered);
        assert(dialog.compare(conf,peel::EN));
        dialog.review=dialog.successfulTrial=true;dialog.show(S::Overrides);
        restored.key(Key::A);restored.key(Key::X);
        assert(conf.game.at("unrelated")=="keep" && conf.game.at("peel_resolution")!=changed.at("peel_resolution"));
        assert(S::write(conf,original));
    }
    {
        Catalog previous(games);
        previous.welcome=false;
        std::ofstream("diagnostic-tail")<<"[peel 1.0] startup\n[launcher] exit=0 memory_guard=0\n";
        previous.interruptedRun("diagnostic-tail");assert(!previous.tools.open);
        std::ofstream("diagnostic-tail")<<"[peel 1.0] Health fast=0";
        previous.interruptedRun("diagnostic-tail");
        assert(previous.tools.open && previous.tools.page==2 && previous.tools.interrupted && !previous.tools.busy());
        previous.key(Key::B);assert(!previous.tools.open);
        previous.interruptedRun("diagnostic-tail");assert(!previous.tools.open);
        puts("PASS interrupted launch, local report offer once, B dismisses without export");
    }
    Catalog recovery(games);
    recovery.session.show(S::Recovery);
    recovery.key(Key::A);assert(recovery.session.notice==-5 && !recovery.launch);
    recovery.key(Key::DOWN);capture("recovery",recovery);
    recovery.key(Key::A);assert(recovery.launch && recovery.session.retry==2);
    assert(peel::read(p.path)==before);
    assert(LibraryTools::profile(p) && LibraryTools::preset(p));
    assert(LibraryTools::profile(p) && p.game==before);
    auto old=before;
    old["compat015.active"]="1";old["compat015.peel_resolution"]="2";old["peel_resolution"]="1";
    assert(S::write(p,old));
    assert(LibraryTools::profile(p) && p.game==before);
    puts("PASS session controls, compatibility rollback, cache confirmation and races, resume guards, recovery, four languages and both panel sizes");
}

static void test_updates021() {
    using namespace peel;
    vector<Item> items={{"A021.3dsx","Alpha","SD 1  /  A021.3dsx"},{"B021.3dsx","Beta","SD 1  /  B021.3dsx"},{"C021.3dsx","Gamma","SD 1  /  C021.3dsx"}};
    for(auto& i:items)ofstream(i.file)<<"probe";
    Catalog c(items);
    auto& p=c.prefs;
    auto original=p.global;
    auto take=[&](string name){
        for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}){
            auto l=language(tag);
            View v(w,w*3/4,l.lang);v.light=w==1024;
            if(c.editing)v.settings(l,items[0],p,false,&c);
            else v.render(l,c);
            if(w==640 && l.lang==KO)for(int i=0;i<2;i++){
                ofstream out("v021-"+name+to_string(i)+".rgb",ios::binary);
                out.write((char*)v.panels[i].data(),w*w*3);
            }
        }
    };
    c.history["run."+c.keys[1]]="99";
    auto duration=profile(items[2].source);
    ofstream(duration.replace_extension(".play"))<<"play1 150 15 3";
    c.key(Key::X);c.changePage(2);
    c.key(Key::UP);assert(c.appRow==AppDiagnostics && p.diagnostics());
    c.key(Key::LEFT);assert(!Preferences().diagnostics());
    take("diagnostics");
    c.key(Key::X);assert(p.diagnostics() && original==p.global);
    c.key(Key::UP);assert(c.appRow==AppIndicator && p.indicator());
    Feedback indicatorBefore(c);c.key(Key::A);
    assert(indicatorBefore.after(c)==Cue::Move && !Preferences().indicator());
    take("indicator");
    c.key(Key::X);assert(p.indicator() && original==p.global);
    c.key(Key::UP);assert(c.appRow==AppAnimations && p.animations());
    Feedback beforeToggle(c);c.key(Key::A);
    assert(beforeToggle.after(c)==Cue::Move && !p.animations() && !Preferences().animations());
    take("animations");
    {
        auto l=language("en");
        View v(640,480,l.lang);
        v.animations=p.animations();
        v.changeScene(1,10);v.changeScene(2,11);
        banana::Damage area[2]{};
        assert(v.lowerFrame(11,area[1])==v.panels[1].data() && v.slidePixels.empty());
        v.settingTabs(l,0);v.settingTabs(l,2);
        v.title(0,string(48,'W'),30,80,18,128,gold,ink);
        v.animate(1000,area);
        assert(!v.nextTick && v.tabSlide.fromX==v.tabSlide.toX && !v.strips[0].overflow);
    }
    c.tap(520,SettingsLayout::list+3*p.pitch()+10);assert(p.animations());
    c.key(Key::LEFT);assert(!p.animations());
    c.key(Key::X);assert(p.animations() && original==p.global);
    puts("PASS animation toggle, immediate tabs, static titles, touch, persistence and reset");
    c.key(Key::UP);assert(c.appRow==2);
    c.key(Key::RIGHT);assert(c.visible[0]==1 && c.index()==0);
    c.key(Key::RIGHT);assert(c.visible[0]==2 && c.index()==0);
    assert(Preferences().order()==LibraryOrder::Time);
    take("sort");
    c.key(Key::X);assert(c.visible[0]==0);
    c.key(Key::UP);assert(c.appRow==1 && p.menuVolume()==75);
    Feedback before(c);c.key(Key::LEFT);assert(before.after(c)==Cue::Move);
    assert(p.menuVolume()==70 && Preferences().menuVolume()==70);
    for(int i=0;i<16;i++)c.key(Key::LEFT);
    assert(p.menuVolume()==0);
    for(int i=0;i<21;i++)c.key(Key::RIGHT);
    assert(p.menuVolume()==100);
    c.tap(370,SettingsLayout::list+1*p.pitch()+10);
    assert(p.menuVolume()==95);
    c.key(Key::X);assert(p.global==original && p.game.empty());
    take("sound");
    c.key(Key::B);
    auto next=p.game;
    next["peel_map_b"]="a";next["peel_map_title"]="Alpha";
    next["peel_quick_resume"]="on";next["unknown_option"]="keep";
    next["peel_fps"]=options[4].choices[(p.index(4,false)+1)%options[4].choices.size()].value;
    assert(SessionTools::write(p,next));
    c.key(Key::MENU);c.key(Key::DOWN);c.key(Key::UP);c.key(Key::A);
    auto& s=c.session;
    assert(s.page==SessionTools::Overrides && s.count()==3);
    take("overrides");
    c.key(Key::A);assert(s.armed);c.key(Key::B);assert(!s.armed && p.game==next);
    c.key(Key::A);c.key(Key::X);
    next.erase("peel_fps");assert(s.count()==2 && p.game==next && read(p.path)==next);
    c.key(Key::DOWN);c.key(Key::A);c.key(Key::X);
    assert(s.count()==1 && p.game.count("unknown_option") && !p.game.count("peel_map_title"));
    c.key(Key::B);c.key(Key::B);c.key(Key::B);
    slot_picture pic{};
    for(int i=0;i<5;++i){
        auto& slot=c.slots.item[i];fs::create_directories(slot.dir);
        ofstream(slot.path)<<"save";
        for(int j=0;j<SLOT_W*SLOT_H;j++)pic.pixels[j]=((j%SLOT_W)<<16)|((j/SLOT_W)<<8)|(i*50);
        pic.mode=i==2?2:0;
        if(i!=1)assert(slot_picture_write(&slot,&pic));
    }
    c.select(0);c.key(Key::START);
    assert(!c.tiles[0].empty() && c.tiles[1].empty() && !c.tiles[4].empty());
    c.tap(280,118);assert(c.resume==2);c.key(Key::A);assert(!c.launch);
    c.tap(420,192);assert(c.resume==3);take("slots");c.key(Key::B);
    assert(c.tiles[3].empty());
    slot_info quick{};
    assert(slot_quick_info(&quick,&c.slots,0));fs::create_directories(quick.dir);
    ofstream(quick.path)<<"quick";assert(slot_picture_write(&quick,&pic));
    take("library");c.key(Key::A);assert(s.page==SessionTools::Continue && s.compatible && !c.launch);
    c.key(Key::B);
    assert(c.index()==0 && !s.load && !c.launch);
    puts("PASS 0.2.1 volume, order, profile reset, five previews, compatibility and quick resume");
}
