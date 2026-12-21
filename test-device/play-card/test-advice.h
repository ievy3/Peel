// SPDX-License-Identifier: GPL-3.0-or-later
#include "card.h"
static void test_advice() {
    using namespace peel::lab;
    vector<Item> items={{"Advice.3dsx","Performance test","SD 1  /  Advice.3dsx"}};
    ofstream(items[0].file)<<"sample";
    Catalog m(items);
    auto& p=m.prefs;
    auto& c=m.lab;
    m.key(Key::MENU);
    m.key(Key::Y);
    assert(c.guided(p) && !c.ctx.empty());
    auto ctx=c.ctx;
    auto base=p.game;
    base["peel_resolution"]="1.5";base["peel_frameskip"]="off";
    base["peel_dynamic_scale"]="off";base["peel_quick_resume"]="on";
    base["peel_upscaling"]="sgsr1";
    assert(SessionTools::write(p,base));
    c.start(p,items[0].file);c.go(2,p);
    ctx=c.ctx;
    auto capture=[&](string name) {
        for(auto lang:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
            auto words=language(lang);
            View v(w,w*3/4,words.lang);
            v.render(words,m);
            checkInkCenter(v,1,24,370,302,46);
            if(w==640 && words.lang==peel::KO)for(int j=0;j<2;j++) {
                ofstream f("advice-"+name+to_string(j)+".rgb",ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[j].data()),w*w*3);
            }
        }
    };
    display_meter meter{};
    meter.hz=60;meter.sampled_us=60000000;meter.thread_us=36000000;
    meter.run=intervals{60000000,2,410000,230000,2880,1620};
    meter.panels.us=60000000;meter.panels.gaps=1680;
    meter.panels.core_samples=58;meter.panels.render_samples=58;
    meter.panels.wait_us=11000000;meter.panels.shader_us=25000;
    auto profile=p.path;
    auto trial=[&](bool temp) {
        fs::path path=profile;
        if(temp){
            path="data/peel/games/once.conf";
            auto copy=base;copy["peel_resolution"]="1.25";
            assert(peel::save(path,copy));
            setenv("PEEL_ADVICE_ORIGINAL",profile.c_str(),1);
        }
        assert(!lab_begin(path.c_str(),ctx.c_str()));
        assert(lab_matches(0,temp?"1.25":"1.5") && lab_matches(6,"off"));
        const char* reported=lab_finish(&meter,shader_report{-1,-1});
        assert(reported);
        unsetenv("PEEL_ADVICE_ORIGINAL");
        c.start(p,items[0].file);c.go(2,p);
        auto plan=advise(c.data,ctx,p);
        if(!temp && !failures(p))
            assert(string(reported)==findingCode(diagnose(c.data,ctx,p,plan)));
        return plan;
    };
    using F=Finding;
    assert(diagnose({},ctx,p,{})==F::Missing);
    intervals boundary{};
    count_interval(&boundary,50000,1);
    count_interval(&boundary,99999,1);
    assert(boundary.holds==0);
    count_interval(&boundary,100000,1);
    assert(boundary.holds==1 && boundary.held==100000);
    meter.audio_measured=1;
    meter.audio_recoveries=3;meter.audio_drop_ms=112;meter.audio_stretch_ms=39;
    panel_temperature(&meter.panels,66,62);
    auto sample=trial(false);
    assert(diagnose(c.data,ctx,p,sample)==F::Both && sample.why==RENDER);
    assert(c.get("run.recoveries")=="3" && c.get("run.dropped_ms")=="112" &&
           c.get("run.stretched_ms")=="39");
    capture("audio");
    assert(diagnose(c.data,"other",p,sample)==F::Changed);
    auto readings=c.data;
    readings["run.time"]="30000000";
    assert(diagnose(readings,ctx,p,{})==F::Partial);
    readings["run.time"]="60000000";readings["run.speed"]="1000";
    readings["run.count"]="0";readings["run.held"]="0";readings["run.wait"]="100000";
    assert(diagnose(readings,ctx,p,{})==F::Audio && !advise(readings,ctx,p).available());
    readings["run.recoveries"]="1";readings["run.dropped_ms"]="99";
    assert(diagnose(readings,ctx,p,{})==F::Stable && advise(readings,ctx,p).why==HEADROOM);
    readings["run.dropped_ms"]="100";
    assert(diagnose(readings,ctx,p,{})==F::Audio);
    readings["run.dropped_ms"]="0"; readings["run.recoveries"]="2";
    assert(diagnose(readings,ctx,p,{})==F::Audio);
    readings["run.speed"]="969";assert(diagnose(readings,ctx,p,{})==F::Slow);
    readings["run.speed"]="970";assert(diagnose(readings,ctx,p,{})==F::Audio);
    readings["run.speed"]="1000";
    readings.erase("run.recoveries");
    assert(diagnose(readings,ctx,p,{})==F::Limited);
    readings["run.count"]="1"; readings["run.held"]="170000";
    assert(diagnose(readings,ctx,p,{})==F::Holds);
    m.key(Key::Y);m.key(Key::LEFT);assert(c.details && c.diagnosis);
    m.tap(590,390);assert(!c.diagnosis && !c.sensors);
    m.key(Key::Y);
    auto originalGlobal=p.global;
    p.global["peel_run_diagnostics"]="off";
    m.key(Key::Y);m.key(Key::LEFT);assert(c.sensors && !c.diagnosis);
    m.key(Key::Y);p.global=originalGlobal;
    meter.audio_measured=0;
    auto a=trial(false);
    assert(!c.data.count("run.recoveries") && !c.data.count("run.dropped_ms"));
    assert(diagnose(c.data,ctx,p,a)==F::Slow);
    puts("PASS local diagnosis, audio gaps, missing readings, off switch, keys and touch");
    assert(a.why==RENDER && a.change()=="peel_resolution=1.25" && a.result==UNTRIED);
    assert(card_open(profile.c_str()));
    for(auto lang:{peel::EN,peel::KO,peel::CN,peel::TW}) {
        auto r=card_advice(lang);
        auto& opt=peel::options[a.row];
        assert(string(r.summary)==adviceHeadline(c.data,p,a,lang));
        assert(r.setting && string(r.setting)==opt.name.get(lang));
        assert(string(r.before)==opt.choices[a.from].title.get(lang));
        assert(string(r.after)==opt.choices[a.to].title.get(lang));
    }
    assert(peel::read(profile)==base && peel::read(file(profile))==c.data);
    card_close();
    assert(card_open("data/peel/games/other.conf") && !card_advice(0).setting);
    card_close();
    puts("PASS pause advice matches the library, preserves the profile and isolates titles");
    capture("gpu");
    auto normal=c.data;
    countExit(p,false);
    assert(advise(normal,ctx,p).available());
    countExit(p,false);countExit(p,false);
    assert(failures(p)==2 && advise(normal,ctx,p).why==UNSTABLE && !advise(normal,ctx,p).available());
    assert(diagnose(c.data,ctx,p,advise(c.data,ctx,p))==F::Failed);
    capture("unstable");
    countExit(p,true);
    assert(!failures(p) && advise(normal,ctx,p).available());
    auto plugin=p;plugin.game["peel_3gx"]="sample.3gx";
    assert(context(plugin,items[0].file)!=ctx);
    auto alt=normal;alt["run.wait"]="100000";alt["run.thread"]="940";
    assert(advise(alt,ctx,p).change()=="peel_frameskip=on");
    alt["run.shader"]="4000000";assert(advise(alt,ctx,p).why==SHADERS && !advise(alt,ctx,p).available());
    alt=normal;alt["run.speed"]="1000";alt["run.wait"]="100000";alt["run.held"]="0";
    assert(advise(alt,ctx,p).change()=="peel_resolution=1.75");
    alt=normal;alt["run.thread"]="999";alt["run.wait"]="3900000";
    assert(advise(alt,ctx,p).why==UNCLEAR);
    for(auto k:{"clean","speed","thread","wait","bottomtime","shader","samples","quality"}) {
        alt=normal;alt.erase(string("run.")+k);assert(!advise(alt,ctx,p).available());
    }
    assert(!advise(normal,"unknown",p).available());
    for(auto key:{"run.clean","run.time","run.samples"}) {
        alt=normal;alt[key]="0";assert(!advise(alt,ctx,p).available());
    }
    m.key(Key::X);assert(!c.guided(p));m.tap(300,390);assert(c.guided(p));
    m.key(Key::A);assert(c.confirm && !m.launch);m.key(Key::B);assert(!c.confirm);
    m.tap(300,225);m.tap(500,448);
    assert(m.launch && c.trialChange=="peel_resolution=1.25" && peel::read(profile)==base);
    m.launch=false;
    assert(trial(true).result==NO_GAIN && peel::read(profile)==base);
    capture("flat");
    meter.run.frames=3440;meter.run.held=210000;meter.run.worst=110000;
    meter.run.gaps=1794;
    meter.panels.gaps=1470;
    assert(trial(true).result==NO_GAIN);
    meter.panels.gaps=1680;meter.invalid=1;
    assert(trial(true).result==INVALID_TRIAL);
    meter.invalid=0;meter.external_stop=1;
    assert(trial(true).result==INVALID_TRIAL);
    meter.external_stop=0;
    assert(trial(true).result==IMPROVED);
    assert(peel::read(profile)==base && c.get("run.speed")=="800");
    capture("gain");
    alt=c.data;alt["run.recoveries"]="0";alt["run.dropped_ms"]="0";alt["try.recoveries"]="2";
    assert(advise(alt,ctx,p).result==NO_GAIN);
    alt["try.recoveries"]="0";assert(advise(alt,ctx,p).result==IMPROVED);
    alt=c.data;alt["try.time"]="82000000";alt["try.bottomtime"]="82000000";
    assert(advise(alt,ctx,p).result==INVALID_TRIAL);
    alt=c.data;alt["try.quality"]="1";assert(advise(alt,ctx,p).result==INVALID_TRIAL);
    alt=c.data;alt["try.shader"]="1500000";assert(advise(alt,ctx,p).result==INVALID_TRIAL);
    alt=c.data;alt["defect"]="1";assert(!advise(alt,ctx,p).available());
    m.key(Key::A);m.key(Key::A);
    assert(!m.launch && c.saved && p.game.at("peel_resolution")=="1.25" && c.canUndo(p));
    auto prior=p.game;
    p.game["peel_resolution"]="2";
    assert(!c.canUndo(p));
    p.game=prior;
    p.game["other"]="later";assert(peel::save(profile,p.game));
    m.key(Key::DOWN);m.key(Key::A);m.key(Key::A);
    base["other"]="later";assert(c.saved && p.game==base && peel::read(profile)==base);
    m.key(Key::UP);m.key(Key::A);
    auto modified=base;modified["peel_resolution"]="2";assert(peel::save(profile,modified));
    m.key(Key::A);assert(c.error && !m.launch && peel::read(profile)==modified);
    puts("PASS guided advice from session telemetry, GPU, CPU, shader waits, headroom and missing samples");
    puts("PASS reversible trial, visual veto, temporary profile, dual-screen regression, stale profile and undo");
}
