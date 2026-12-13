// SPDX-License-Identifier: GPL-3.0-or-later
static void test_lab(Catalog& m) {
    using namespace peel::lab;
    auto& c=m.lab;
    const auto profile=m.prefs.path;
    fs::create_directories("runtime/mesa");
    for (auto name:{"Demo.3dsx","runtime/peel","runtime/azahar_libretro.so","runtime/mesa/libgallium.so"})
        std::ofstream(name)<<"sample";
    auto capture=[&](string name) {
        for (auto lang:{"en","ko","zh-cn","zh-hant"}) for (int w:{640,1024}) {
            auto words=language(lang);
            View v(w,w*3/4,words.lang);
            v.render(words,Item{},m);
            if (w==640 && words.lang==peel::KO) for (int j=0;j<2;++j) {
                std::ofstream f(name+(j?"-ko.rgb":"-top-ko.rgb"),std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[j].data()),640*480*4);
            }
        }
    };
    auto select=[&] { m.key(Key::A); m.key(Key::A); assert(!c.error); };
    auto reload=[&] { m.key(Key::B); assert(!c.open); m.key(Key::X); assert(c.open); };
    const auto original=m.prefs.game;
    m.key(Key::Y);
    assert(c.page==2 && c.open && !m.launch);
    m.key(Key::A);
    assert(c.page==1 && !c.ready());
    m.key(Key::B);
    m.tap(519,348);
    assert(c.page==3 && c.open);
    m.key(Key::B);
    m.key(Key::SELECT);
    assert(c.page==3 && c.open);
    m.key(Key::B);
    m.tap(301,348);
    assert(c.page==2 && c.open);
    m.key(Key::B);
    m.tap(130,348);
    assert(c.open && !c.ctx.empty() && !c.error);
    capture("history-empty");
    {
        View v(640,480,peel::KO);
        auto words=language("ko");
        v.render(words,Item{},m);
        assert(!v.nextTick);
        m.key(Key::R);
        v.render(words,Item{},m);
        auto started=v.motion.start;
        assert(v.nextTick && peel_moving(&v.motion,started+50));
        assert(peel_position(0,100,70)>50 && peel_position(100,0,140)==0);
        banana::Damage dirty[2]{};
        v.animate(started+50,dirty);
        assert(dirty[0].empty() && !dirty[1].empty());
        v.animate(started+141,dirty);
        assert(!v.nextTick && v.panels[1][61*640+230]==gold);
        m.key(Key::L);
    }
    m.key(Key::R);
    m.key(Key::A);
    assert(c.ready() && c.row==1);
    m.key(Key::LEFT);
    assert(c.get("B")[0]=='1');
    m.tap(251,158);
    assert(c.row==2 && c.get("B")[1]=='1');
    m.tap(560,158);
    assert(c.get("B")[1]=='2' && m.prefs.game==original);
    capture("compare");
    m.tap(300,448);
    assert(c.previewA);
    m.tap(495,355);
    assert(c.confirm && m.prefs.game==original);
    m.key(Key::B);
    assert(!c.confirm && c.open);
    auto ctx=c.ctx;
    auto test=[&](int held,int worst,int skipped=-1) {
        assert(lab_begin(profile.c_str(),ctx.c_str()));
        assert(lab_matches(0,peel::options[0].choices[m.prefs.index(0,true)].value.c_str()));
        assert(!lab_matches(0,"20") && !lab_matches(0,nullptr));
        display_meter meter{};
        meter.startup=1300000;
        meter.hz=60;
        meter.phase=TR_DONE;
        meter.run=meter.trial=intervals{TRIAL_US,4,(uint64_t)held,(uint64_t)worst,10800,5400};
        assert(lab_finish(&meter,shader_report{skipped<0?-1:23000,skipped}));
        reload();
    };
    for (int side:{0,1}) {
        if (side) {
            m.key(Key::R); m.key(Key::UP); select();
            assert(snapshot(m.prefs)==c.get("B"));
        }
        for (int i:{0,1,2}) {
            test((side?600000:1000000)+i*20000,side?211000:310000,i==1?0:-1);
            assert(pending(c.data)==side && decision(c.data,ctx)==REVIEW);
            assert(!lab_begin(profile.c_str(),ctx.c_str()));
            if (i==2 && !side) {
                assert(number(c.data,"prev.shader")==23000 && number(c.data,"run.shader")==-1);
                capture("review");
                m.tap(304,447);
                assert(c.details);
                capture("history-details");
                m.key(Key::Y);
                assert(!c.details);
            }
            select();
            assert(countRuns(c.data,side)==i+1 && pending(c.data)<0);
            if (!side || i<2) assert(decision(c.data,ctx)==MORE);
        }
    }
    assert(decision(c.data,ctx)==RECOMMEND);
    auto invalid=c.data;
    invalid["b.1.speed"]="broken";
    assert(decision(invalid,ctx)==MORE);
    invalid=c.data;
    invalid["b.0.speed"]=invalid["b.1.speed"]="980";
    assert(decision(invalid,ctx)==REGRESSION);
    invalid=c.data;
    invalid["b.0.held"]=invalid["b.1.held"]="876543";
    assert(decision(invalid,ctx)==SMALL);

    m.key(Key::R); m.key(Key::UP); m.key(Key::UP); select();
    assert(m.prefs.game==original);
    m.key(Key::B); m.key(Key::Y);
    assert(c.open && c.page==2);
    capture("recommend");
    m.key(Key::Y);
    assert(c.details && !c.confirm);
    capture("recommend-details");
    m.tap(300,450);
    assert(!c.details);
    m.key(Key::A);
    Feedback applying(m);
    m.key(Key::A);
    assert(applying.after(m)==peel::Cue::Saved);
    assert(snapshot(m.prefs)==c.get("B") && c.canUndo(m.prefs));
    m.prefs.game["unrelated"]="later";
    assert(peel::save(profile,m.prefs.game));
    std::ofstream("runtime/azahar_libretro.so",std::ios::app)<<"another core";
    reload();
    m.tap(395,35); m.key(Key::DOWN); select();
    assert(m.prefs.game.at("unrelated")=="later");
    m.prefs.game.erase("unrelated");
    assert(m.prefs.game==original && peel::save(profile,m.prefs.game));
    assert(decision(c.data,c.ctx)==CHANGED);
    m.key(Key::L); select(); m.key(Key::RIGHT);
    ctx=c.ctx;
    test(850000,250000,2);
    assert(decision(c.data,ctx)==DEFECT && pending(c.data)<0);
    m.key(Key::R); select(); m.key(Key::RIGHT);
    test(850000,250000);
    m.key(Key::DOWN); select();
    assert(decision(c.data,ctx)==DEFECT && !c.canUndo(m.prefs));
    m.key(Key::R); select(); m.key(Key::RIGHT);
    setenv("AZAHAR_GL_ASYNC_SHADERS","3",1);
    test(850000,250000);
    assert(c.get("run.rejected")=="log" && pending(c.data)<0);
    unsetenv("AZAHAR_GL_ASYNC_SHADERS");
    m.key(Key::B);
    assert(m.cardOpen && !m.launch);
    m.key(Key::X);
    m.key(Key::L);
    assert(c.page==3);
    m.key(Key::DOWN); m.key(Key::A);
    assert(!scaleMode(m.prefs) && c.error); // 1.25x stays fixed
    m.prefs.game["peel_resolution"]="1";
    assert(peel::save(profile,m.prefs.game));
    m.tap(323,330);
    assert(c.confirm && !scaleMode(m.prefs));
    m.key(Key::B);
    assert(!scaleMode(m.prefs));
    m.tap(323,330); m.tap(323,330);
    assert(scaleMode(m.prefs)==2 && card_scale_mode(profile.c_str())==2);
    assert(!lab_begin(profile.c_str(),ctx.c_str()));
    display_meter autoMeter{};
    autoMeter.scale_mode=2; autoMeter.scale_status=(3<<16)|1|2|4|64|128;
    assert(lab_finish(&autoMeter,shader_report{-1,-1}));
    reload(); m.tap(510,28);
    assert(c.page==3 && number(c.data,"run.scale")==autoMeter.scale_status);
    assert(c.row==2);
    m.key(Key::UP);
    capture("auto");
    assert(scaleMode(m.prefs)==2);
    m.key(Key::UP); m.key(Key::A);
    assert(c.confirm && scaleMode(m.prefs)==2);
    capture("confirm");
    m.tap(42,449);
    assert(!c.confirm && scaleMode(m.prefs)==2);
    m.tap(535,449); m.tap(535,449);
    assert(!scaleMode(m.prefs) && card_scale_mode(profile.c_str())==0);
    assert(!peel::read(profile).count("peel_dynamic_scale"));
    m.prefs.game=original;
    assert(peel::save(profile,original));
    m.key(Key::B);
    puts("PASS cursor easing and idle stop, summary/detail toggles, save confirmation tone");
    puts("PASS auto scale tab, touch, 1x guard, fixed restore, session report and trial exclusion");
    puts("PASS A/B edit, cancel, review, medians, guardrails, application, undo, changed build and visual veto");
}
