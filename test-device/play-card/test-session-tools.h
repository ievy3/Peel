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
            view.render(words,Item{},shown);
            if(w==640 && words.lang==peel::KO)for(int j=0;j<2;j++) {
                std::ofstream out("session-"+name+std::to_string(j)+".rgb",std::ios::binary);
                out.write(reinterpret_cast<char*>(view.panels[j].data()),w*w*3);
            }
        }
    };
    auto& p=m.prefs;auto& s=m.session;
    assert(peel::options[10].key=="peel_shader_cache");
    assert(!S::enabled(p));
    m.key(Key::MENU);capture("card",m);m.tap(390,31);assert(s.page==S::Desk);
    m.key(Key::A);assert(S::enabled(p));capture("desk",m);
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
    s.cache.scan(id);assert(s.cache.files.size()==3);
    m.key(Key::A);assert(s.armed);
    m.key(Key::A);assert(s.armed && fs::exists(compiled/file));
    m.key(Key::B);assert(!s.armed && fs::exists(compiled/file));
    m.key(Key::A);std::ofstream(compiled/file)<<"changed";
    m.key(Key::X);assert(s.notice<0 && fs::exists(compiled/file));
    m.key(Key::A);m.key(Key::X);
    assert(!fs::exists(compiled/file) && fs::exists(raw/file) && fs::exists(other));
    fs::last_write_time(other,fs::file_time_type::clock::now()-std::chrono::hours(24*91));
    s.cache.scan(id);m.key(Key::DOWN);m.key(Key::DOWN);m.key(Key::A);
    assert(s.armed);capture("cache",m);m.key(Key::X);
    assert(!fs::exists(other) && fs::exists(raw/file) && fs::exists(compiled/"a.bin"));
    m.key(Key::B);assert(s.row==1 && s.count()==3);
    m.key(Key::DOWN);m.key(Key::A);assert(!s.page && m.lab.open && m.lab.page==2);
    m.key(Key::B);assert(m.cardOpen && !s.page);
    m.key(Key::DOWN);assert(s.page==S::Desk);m.key(Key::B);
    slot_info q{};slot_picture pic{};
    assert(slot_quick_info(&q,&m.slots,0));fs::create_directories(q.dir);
    std::ofstream(q.path)<<"auto";
    m.key(Key::A);assert(!m.launch && s.page==S::Continue && !s.compatible);
    m.key(Key::UP);m.key(Key::A);assert(!m.launch);m.key(Key::B);
    pic.mode=2;assert(slot_picture_write(&q,&pic));
    m.key(Key::A);assert(!s.compatible && s.row==1);m.key(Key::B);
    pic.mode=0;assert(slot_picture_write(&q,&pic));
    m.key(Key::A);assert(s.compatible && !s.row);capture("resume",m);
    m.tap(310,433);assert(m.launch && s.load && m.resume==-1);
    Catalog normal(games);normal.key(Key::A);normal.key(Key::DOWN);normal.key(Key::A);
    assert(normal.launch && !normal.session.load);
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
