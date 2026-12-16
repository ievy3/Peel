// SPDX-License-Identifier: GPL-3.0-or-later
static void test_learning() {
    using namespace peel::learning;
    vector<Item> items={{"Learn.3dsx","Performance test","SD 1  /  Learn.3dsx"}};
    auto rom=items[0].file;
    ofstream(rom)<<"synthetic";
    Catalog m(items);
    auto& p=m.prefs;
    m.key(Key::MENU);m.key(Key::Y);
    auto base=p.game;
    base["peel_resolution"]="1.5";base["peel_frameskip"]="off";
    base["peel_dynamic_scale"]="off";base["peel_upscaling"]="sgsr1";
    assert(SessionTools::write(p,base));
    auto id=gameId(p.path);
    auto stats=[&]{return Database().readStats(id);};
    display_meter meter{};
    meter.hz=60;meter.sampled_us=60000000;meter.thread_us=36000000;
    meter.run=intervals{60000000,2,410000,230000,2880,1620};
    meter.panels.us=60000000;meter.panels.gaps=1680;
    meter.panels.core_samples=58;meter.panels.render_samples=58;
    meter.panels.wait_us=11000000;meter.panels.shader_us=25000;
    panel_temperature(&meter.panels,64,61);
    auto run=[&] {
        p.prepare(rom);
        auto ctx=peel::lab::context(p,rom);
        setenv("PEEL_LEARN_CONTEXT",peel::lab::context(p,rom,true).c_str(),1);
        assert(!lab_begin(p.path.c_str(),ctx.c_str()));
        assert(lab_finish(&meter,shader_report{-1,-1}));
        unsetenv("PEEL_LEARN_CONTEXT");
    };
    meter.invalid=1;run();meter.invalid=0;
    meter.external_stop=1;run();meter.external_stop=0;
    meter.scale_mode=1;run();meter.scale_mode=0;
    meter.run.us=59999999;run();meter.run.us=60000000;
    meter.panels.shader_us=650000;run();meter.panels.shader_us=25000;
    assert(stats().bytes==0);
    for(int i=0;i<3;i++)run();
    auto a=stats();
    assert(a.bytes==128 && a.records.size()==1 && a.records[0].count==3);
    auto sample=a.records.front();
    assert(sample.confidence()==1 && sample.seconds==180 && sample.mean[Record::Heat]==64);
    auto better=base;
    better["peel_resolution"]="1.25";better["peel_frameskip"]="on";
    assert(SessionTools::write(p,better));
    meter.run=intervals{60000000,1,90000,90000,3600,1800};
    for(int i=0;i<6;i++)run();
    assert(stats().bytes==256 && stats().records.back().confidence()==2);
    assert(SessionTools::write(p,base));
    auto& l=m.learning;
    m.key(Key::START);
    assert(l.open && l.best==0 && l.stats.records[0].count==6);
    assert(l.comparison() && l.comparison()->count==3);
    auto other=l.stats.records[1];
    l.stats.records[1].count=2;assert(!l.comparison());
    l.stats.records[1]=other;l.stats.records[1].ctx++;assert(!l.comparison());
    l.stats.records[1]=other;
    puts("PASS only compare confident runs with matching game and context");
    for(auto lang:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
        auto words=language(lang);
        View v(w,w*3/4,words.lang);
        v.render(words,Item{},m);
        if(w==640 && words.lang==peel::KO)for(int j=0;j<2;j++) {
            ofstream f("learning"+to_string(j)+".rgb",ios::binary);
            f.write(reinterpret_cast<char*>(v.panels[j].data()),w*w*3);
        }
    }
    m.key(Key::RIGHT);m.key(Key::A);assert(!l.confirm);
    m.key(Key::LEFT);m.key(Key::A);assert(l.confirm && p.game==base);
    m.key(Key::A);assert(l.notice==1 && p.game.at("peel_resolution")=="1.25" && p.game.at("peel_frameskip")=="on");
    m.key(Key::DOWN);m.key(Key::A);m.key(Key::A);
    assert(p.game==base && !peel::learning::canUndo(p));
    m.key(Key::UP);m.key(Key::A);
    ofstream(rom,ios::app)<<"changed";
    m.key(Key::A);assert(p.game==base && l.notice==-1 && l.stats.records.empty());
    auto saved=peel::read(peel::lab::file(p.path));
    sample.game=id+1;
    assert(Database(true).add(sample));
    m.key(Key::DOWN);m.key(Key::DOWN);m.key(Key::A);m.key(Key::B);
    assert(stats().total==3);
    m.key(Key::A);m.key(Key::X);
    assert(stats().total==1 && stats().records.empty());
    m.key(Key::DOWN);m.key(Key::A);m.key(Key::X);
    assert(!stats().bytes && peel::read(peel::lab::file(p.path))==saved && peel::read(p.path)==base);
    m.key(Key::B);
    assert(!l.open);
    Catalog settings(items);
    settings.key(Key::X);settings.key(Key::R);settings.key(Key::START);
    assert(settings.learning.open && settings.learning.id==id && settings.learning.stats.records.empty());
    settings.key(Key::B);
    assert(settings.editing && !settings.learning.open && settings.prefs.section()==1);
    puts("PASS learning filters, repeated sessions, confidence, recommendation, undo, changed game, isolated reset");
    sample.game=id;
    for(int i=1;i<=33;i++) {
        sample.ctx=i;sample.mean[Record::Speed]=i==9?300:900;
        assert(Database(true).add(sample));
    }
    auto compact=stats();
    assert(compact.total==32 && compact.bytes==4096);
    for(auto& r:compact.records)assert(r.ctx!=9);
    sample.mean[Record::Speed]=900;
    for(int i=0;i<4;i++)assert(Database(true).add(sample));
    sample.mean[Record::Speed]=500;assert(Database(true).add(sample));
    for(auto& r:stats().records)if(r.ctx==33)assert(r.mean[Record::Speed]==800 && !r.confidence());
    ofstream full("full.bin",ios::binary);
    for(size_t i=1;i<=maxBytes/sizeof(Record);i++) {
        sample.game=sample.sequence=i;
        sample.checksum=digest(&sample,offsetof(Record,checksum));
        full.write(reinterpret_cast<char*>(&sample),sizeof sample);
    }
    full.close();
    sample.game=999999;
    assert(Database(true,"full.bin").add(sample));
    auto capped=Database(false,"full.bin").readStats(1);
    assert(capped.ok && capped.total==78112 && capped.records.empty() && fs::file_size("full.bin")==maxBytes);
    assert(Database(false,"full.bin").readStats(sample.game).records.size()==1);
    fstream bad("full.bin",ios::binary|ios::in|ios::out);
    bad.write("x",1);bad.close();
    assert(Database(false,"full.bin").readStats(sample.game).records.empty());
    assert(Database(true,"full.bin").add(sample));
    fs::create_symlink("full.bin","alias.bin");
    assert(!Database(true,"alias.bin").reset(0,true));
    assert(Database(true).reset(0,true));
    puts("PASS learning 32 per game, weighted updates, 78112 slots under 10 MB, corruption and symlink guards");
}
