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
            v.render(words,m);
            if(name=="auto") {
                for(int row=0;row<c.length();++row)
                    checkInkCenter(v,1,71,scaleTop+scalePitch*row,278,scaleHeight);
                checkInkCenter(v,1,487,scaleTop+2*scalePitch+7,117,32);
                for(int i=minimumRow;i<c.length();++i)
                    checkInkCenter(v,1,450,scaleTop+i*scalePitch,122,scaleHeight);
                if (words.lang==peel::EN) {
                    // The leading B in both English labels must start on the
                    // same scanline relative to its own row, despite the y.
                    auto firstInk=[&](int row) {
                        int y=v.px(scaleTop+row*scalePitch);
                        for (int j=v.px(4);j<v.px(scaleHeight-4);++j)
                            for (int x=v.px(71);x<v.px(82);++x)
                                if (((v.panels[1][(y+j)*v.w+x]>>16)&255)>=125) return j;
                        return -1;
                    };
                    assert(firstInk(1)>0 && firstInk(1)==firstInk(2));
                }
            }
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
        v.render(words,m);
        assert(!v.nextTick);
        m.key(Key::R);
        v.render(words,m);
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
    m.tap(560,300);assert(c.row==6 && c.get("A")[5]!=c.get("B")[5]);
    assert(compareMarker(c.row)==288 && compareMarker(7)==338);
    capture("compare");
    m.tap(560,300);assert(c.get("A")[5]==c.get("B")[5]);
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
        meter.test_panels.us=TRIAL_US;
        meter.test_panels.gaps=5400;
        meter.test_panels.inputs=4;meter.test_panels.lag_us=72000;
        panel_temperature(&meter.test_panels,65,62);
        meter.test_panels.core_samples=1;meter.test_panels.checks=100;meter.test_panels.reused=85;
        meter.panels=meter.test_panels;
        meter.panels.core_samples=0; // Legacy shader log only for the session summary.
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
    auto scaledTest=c.data;
    scaledTest["A"].back()='0'; scaledTest["B"].back()='1';
    assert(decision(scaledTest,ctx)==NO_SCALE_DATA);
    for (int side:{0,1}) for (int i=0;i<3;i++) {
        scaledTest[sample(side,i)+"quality"]="0";
        scaledTest[sample(side,i)+"scaled"]=side?"78":"0";
    }
    assert(decision(scaledTest,ctx)==RECOMMEND);
    scaledTest["b.1.scaled"]="0";
    assert(decision(scaledTest,ctx)==NO_SCALE_DATA);
    scaledTest["b.1.quality"]="1";
    assert(decision(scaledTest,ctx)==DEFECT);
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
    m.key(Key::RIGHT);
    assert(c.sensors && median(c.data,1,"latency")==18000 && median(c.data,1,"gpu")==62);
    assert(median(c.data,0,"wait")==-1);
    capture("recommend-panels");
    m.tap(42,390);assert(!c.sensors);
    auto dropped=c.data;
    dropped.erase("b.1.bottom");assert(decision(dropped,ctx)==INCOMPLETE);
    dropped["b.1.bottom"]=dropped["b.0.bottom"]="290";assert(decision(dropped,ctx)==LOWER);
    dropped["b.1.quality"]="1";assert(decision(dropped,ctx)==DEFECT);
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
    assert(!scaleMode(m.prefs) && c.confirm && !c.error);
    m.key(Key::B);
    assert(m.prefs.index(0,true)==2); // 1.25x is the ceiling.
    m.tap(323,scaleTop+2*scalePitch+20);
    assert(c.confirm && !scaleMode(m.prefs));
    m.key(Key::B);
    assert(!scaleMode(m.prefs));
    m.tap(323,scaleTop+2*scalePitch+20); m.tap(323,scaleTop+2*scalePitch+20);
    assert(scaleMode(m.prefs)==2 && card_scale_mode(profile.c_str())==2);
    const char* minimum=nullptr;
    auto checkMinimum=[&](int expected) {
        assert(topMinimum(m.prefs)==expected);
        assert(card_scale_profile(profile.c_str(),&minimum,nullptr)==2);
        assert(peel::options[0].choices[expected].value==minimum);
    };
    for(const auto* saved:{"0","1","2","3","12",""}) {
        setenv("PEEL_RESTORE_MODE",saved,1);
        int expected=string(saved)=="0"?0:string(saved)=="1"?1:2;
        assert(card_scale_mode(profile.c_str())==expected);
    }
    unsetenv("PEEL_RESTORE_MODE");
    assert(card_scale_mode(profile.c_str())==2 && peel::read(profile)==m.prefs.game);
    checkMinimum(1);
    m.key(Key::DOWN);
    assert(c.row==minimumRow);
    m.key(Key::LEFT);
    checkMinimum(0);
    capture("auto-low");
    m.key(Key::LEFT);
    checkMinimum(3);
    capture("auto-clamped");
    m.tap(420,scaleTop+scalePitch*minimumRow+22);
    checkMinimum(2);
    m.tap(570,scaleTop+scalePitch*minimumRow+22);
    checkMinimum(3);
    m.key(Key::A);
    checkMinimum(0);
    m.key(Key::RIGHT);
    checkMinimum(1);
    assert(!peel::read(profile).count("peel_top_min"));
    assert(c.length()==bottomMinimumRow+1);
    {
        auto alt=m.prefs;
        alt.game["peel_renderer"]="vulkan";
        Controls other;
        other.go(3,alt);
        assert(other.length()==minimumRow+1);
        other.tap(alt,580,scaleTop+bottomMinimumRow*scalePitch+20);
        assert(other.row==2 && !alt.game.count("peel_bottom_min"));
    }
    m.key(Key::DOWN);
    assert(c.row==bottomMinimumRow && bottomMinimum(m.prefs)==0);
    m.key(Key::RIGHT);
    const char* bottom=nullptr;
    assert(card_scale_profile(profile.c_str(),&minimum,&bottom)==2);
    assert(std::string(bottom)=="1" && std::string(minimum)=="1");
    const int shared=m.prefs.shared.picks[2];
    m.prefs.shared.picks[2]=5;
    assert(autoCeiling(m.prefs,true)==1);
    capture("auto-bottom");
    assert(setScale(m.prefs,1));
    assert(card_scale_profile(profile.c_str(),&minimum,&bottom)==1);
    assert(std::string(bottom)=="1" && std::string(minimum)=="1");
    assert(setScale(m.prefs,0));
    assert(card_scale_profile(profile.c_str(),&minimum,&bottom)==0);
    assert(std::string(bottom)=="0.75" && bottomMinimum(m.prefs)==1);
    assert(setScale(m.prefs,2));
    m.tap(420,scaleTop+scalePitch*bottomMinimumRow+22);
    assert(!peel::read(profile).count("peel_bottom_min") && autoCeiling(m.prefs,true)==0);
    m.key(Key::LEFT);
    assert(bottomMinimum(m.prefs)==3 && autoCeiling(m.prefs,true)==2);
    m.key(Key::RIGHT);
    m.prefs.shared.picks[2]=shared;
    assert(!peel::read(profile).count("peel_bottom_min"));
    m.key(Key::UP);
    m.key(Key::UP);
    assert(!lab_begin(profile.c_str(),ctx.c_str()));
    display_meter autoMeter{};
    autoMeter.scale_mode=2; autoMeter.scale_status=(3<<16)|1|2|4|64|128;
    assert(lab_finish(&autoMeter,shader_report{-1,-1}));
    reload(); m.tap(510,28);
    assert(c.page==3 && number(c.data,"run.scale")==autoMeter.scale_status);
    assert(c.row==2);
    m.key(Key::UP);
    capture("auto");
    const int previousBottom=m.prefs.shared.picks[2];
    m.prefs.shared.picks[2]=5; // 0.75x on disk
    assert(autoCeiling(m.prefs,false)==2 && autoCeiling(m.prefs,true)==0);
    put(c.data,"run.scale",(1<<16)|1|8|128);
    capture("auto-capped");
    for (int id:{0,1,2,3,4}) {
        m.prefs.shared.picks[2]=id;
        assert(autoCeiling(m.prefs,true)==(id==1?1:2));
    }
    m.prefs.shared.picks[2]=previousBottom;
    put(c.data,"run.scale",autoMeter.scale_status);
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
    Controls legacy;
    legacy.data["applied"]=snapshot(m.prefs,true).substr(0,5);
    legacy.data["undo"]="-----";
    assert(legacy.canUndo(m.prefs));
    assert(legacy.undoCode(m.prefs)=="-----"+snapshot(m.prefs,true).substr(5));
    auto before=snapshot(m.prefs,true);
    auto changed=before;changed.back()='1';
    assert(setProfile(m.prefs,changed) && snapshot(m.prefs).back()=='1');
    assert(legacy.undoCode(m.prefs)=="-----1");
    assert(setProfile(m.prefs,before) && m.prefs.game==original);
    puts("PASS dual panel medians, missing telemetry, visual veto, 0.1.7 undo and inherited half scale");
    puts("PASS cursor easing and idle stop, summary/detail toggles, save confirmation tone");
    puts("PASS auto scale tab, touch, 1.25x ceiling, fixed restore, session report and trial exclusion");
    puts("PASS A/B edit, cancel, review, medians, guardrails, application, undo, changed build and visual veto");
}
