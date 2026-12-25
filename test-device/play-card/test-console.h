// SPDX-License-Identifier: GPL-3.0-or-later
// Console name and Play Coins (#55) on synthetic NAND files.
static void test_console_info() {
    using C=peel::ConsoleInfo;
    const auto root=C::nand();
    assert(fs::current_path().string().size()>1 && !fs::exists(C::config()) && !fs::exists(C::coinFile()));
    vector<Item> items={{"First.3dsx","First","SD 1  /  Console.3dsx"}};
    Catalog c(items);
    auto raw=[](const fs::path& f){
        std::ifstream in(f,std::ios::binary);
        return string(std::istreambuf_iterator<char>(in),{});
    };
    auto put=[](const fs::path& f,const string& d){
        fs::create_directories(f.parent_path());
        std::ofstream(f,std::ios::binary)<<d;
    };
    auto take=[&](const string& name){
        for(auto tag:{"en","ko","zh-cn","zh-hant"})for(int w:{640,1024}) {
            auto l=language(tag);
            View v(w,w*3/4,l.lang);v.light=w==1024;
            v.render(l,c);
            if(w==640)for(int i=0;i<2;++i) {
                std::ofstream out("console-"+name+"-"+tag+std::to_string(i)+".rgb",std::ios::binary);
                out.write(reinterpret_cast<const char*>(v.panels[i].data()),w*w*3);
            }
        }
    };
    auto open=[&]{
        c.key(Key::X);c.changePage(DISPLAY_MANAGE);
        c.tile=Catalog::Hub::Installer;c.tap(515,153);
        assert(c.tools.open && c.tools.page==8 && !c.tools.busy());
    };
    auto& t=c.tools;
    // Nothing to edit before the emulator made its files. No key may create them.
    open();take("missing");
    for(auto k:{Key::A,Key::X,Key::DOWN,Key::A,Key::RIGHT,Key::LEFT})c.key(k);
    assert(!c.renaming && !fs::exists(C::config()) && !fs::exists(C::coinFile()));
    c.key(Key::B);assert(!t.open && c.editing && c.hub);
    c.key(Key::B);

    string config(0x8000,'\0');
    auto w16=[&](string& d,size_t at,unsigned v){d[at]=char(v);d[at+1]=char(v>>8);};
    auto w32=[&](string& d,size_t at,unsigned v){w16(d,at,v&0xffff);w16(d,at+2,v>>16);};
    w16(config,0,3);w16(config,2,0x455C);
    const unsigned ids[]={0x00050005,0x000A0000,0x000A0001},sizes[]={0x20,0x1C,2},offsets[]={0x455C,0x457C,0x0c1d};
    for(int i=0;i<3;i++) {
        w32(config,4+i*12,ids[i]);w32(config,8+i*12,offsets[i]);
        w16(config,12+i*12,sizes[i]);w16(config,14+i*12,0xE);
    }
    for(int i=0;i<0x20;i++)config[0x455C+i]=char(i+1);
    const char* azahar="AZAHAR";
    for(int i=0;i<6;i++)w16(config,0x457C+2*i,azahar[i]);
    w32(config,0x457C+24,0x01020304);
    string coins("\x00\x4F\0\0\x2A\0\x03\0\x11\0\0\0\x22\0\0\0\xDE\x07\x0C\x1D",20);
    put(C::config(),config);put(C::coinFile(),coins);
    auto outside=[&](const string& d){string x=d;x.replace(0x457C,20,20,'\0');return x;};

    open();
    assert(t.console.name=="AZAHAR" && t.console.coins==42);
    take("name");
    c.key(Key::A);assert(c.renaming && c.typing==1 && keyboard_display(0)->limit==10);
    take("typing-name");
    c.key(Key::START);assert(c.renaming && *keyboard_display(0)->error);
    c.key(Key::SELECT);
    assert(!c.renaming && !c.typing && t.open && t.console.name=="AZAHAR" && raw(C::config())==config);
    c.key(Key::A);c.key(Key::A);c.key(Key::START);
    assert(!c.renaming && t.notice=="ok" && t.console.name=="1" && !c.namesChanged);
    assert(outside(raw(C::config()))==outside(config));
    // Full length, Korean and limits
    assert(t.console.setName("  가나다라마바사아자차 ",false) && t.console.name=="가나다라마바사아자차");
    take("long");
    auto korean=raw(C::config());
    for(string bad:{string("abcdefghijk"),string("   "),string("a\nb"),string("\xF0\x9F\x98\x80"),string("\xff")})
        assert(!t.console.setName(bad,false) && raw(C::config())==korean);
    // A resumed state can put the old name back. The choice is applied again at launch.
    put(C::config(),config);C::apply();assert(raw(C::config())==korean);
    put(C::config(),config.substr(0,0x4000));C::apply();assert(raw(C::config()).size()==0x4000);
    for(int i=0;i<3;i++) {
        auto bad=config;
        if(i==0)w16(bad,0,2000);
        if(i==1)w32(bad,8+12,0x7ff0);
        if(i==2)w16(bad,12+12,0x20);
        put(C::config(),bad);C::apply();assert(raw(C::config())==bad && !t.console.setName("x",false));
    }
    put(C::config(),config);
    c.key(Key::X);assert(t.notice=="ok" && t.console.name=="AZAHAR" && raw(C::config())==config);
    assert(!peel::read(peel::namesPath).count(C::nameKey));
    C::apply();assert(raw(C::config())==config);

    c.key(Key::DOWN);assert(t.row==1);
    c.key(Key::RIGHT);assert(t.console.coins==52);
    auto changed=raw(C::coinFile());changed[4]=coins[4];assert(changed==coins);
    c.key(Key::LEFT);assert(raw(C::coinFile())==coins);
    take("coins");
    c.key(Key::A);assert(c.renaming && c.typing==2 && keyboard_display(0)->numeric);
    take("typing-coins");
    c.key(Key::START);assert(c.renaming && *keyboard_display(0)->error);
    auto digit=[&](char n){
        const auto* v=keyboard_display(0);
        for(int i=0;i<v->count;i++)if(v->keys[i].action==KB_LETTER && v->keys[i].value==n) {
            c.tap(v->keys[i].x+5,v->keys[i].y+5);return;
        }
        assert(false);
    };
    digit('3');digit('0');digit('0');c.key(Key::START);
    assert(!c.renaming && t.console.coins==300 && t.notice=="ok");
    c.key(Key::RIGHT);assert(t.console.coins==300);
    c.key(Key::A);digit('9');digit('9');digit('9');c.key(Key::START);
    assert(!c.renaming && t.console.coins==300 && t.notice=="ok");
    auto kept=raw(C::coinFile());fs::remove(C::coinFile());
    c.key(Key::LEFT);assert(t.notice=="error");take("error");
    c.key(Key::B);put(C::coinFile(),kept);c.key(Key::A);c.key(Key::DOWN);assert(t.open && t.row==1);
    c.tap(100,130);assert(t.row==0);
    c.tap(100,240);assert(t.row==1);
    c.tap(420,240);assert(t.console.coins==290);
    c.tap(590,240);assert(t.console.coins==300);
    c.tap(100,440);assert(!t.open && c.editing && c.hub);
    int left=0;
    for(auto& e:fs::recursive_directory_iterator(root))left+=e.is_regular_file();
    assert(left==2);  // no temporary files
    // CFG stores short data inline. Preserve other bytes and reject stale changes.
    assert(!C::location(config));
    w16(config,0,4);w32(config,40,0xb0000);w32(config,44,0x31020000);
    w16(config,48,4);w16(config,50,14);
    put(C::config(),config);
    assert(!C::setLocation(100,0,1,2));
    assert(C::setLocation(100,0,49,2));
    auto relocated=config;w32(relocated,44,0x64000000);
    assert(raw(C::config())==relocated);
    auto backup=C::config().string()+".before-location";
    assert(raw(backup)==config);
    c.prefs.local=false;c.openMiis();
    using M=Catalog::MiiMenu;
    assert(c.mi.maker<0 && c.mi.size()==4);
    take("miis");
    c.key(Key::A);assert(c.mi.page==M::List);
    c.key(Key::B);c.key(Key::UP);c.key(Key::A);
    assert(c.mi.page==M::Location && c.mi.region==0);
    c.key(Key::A);assert(c.mi.page==M::Country);
    c.key(Key::RIGHT);c.key(Key::B);
    assert(c.mi.page==M::Location && c.mi.region==0);
    c.key(Key::DOWN);c.key(Key::A);
    digit('2');digit('5');digit('6');c.key(Key::START);
    assert(!c.renaming && c.mi.status=="range" && c.mi.region==0);
    c.key(Key::A);digit('1');c.key(Key::START);
    assert(!c.renaming && c.mi.region==1);
    c.key(Key::DOWN);c.key(Key::A);
    assert(c.mi.page==M::Main && c.mi.status=="saved");
    assert(raw(backup)==config && C::le(raw(C::config()),44,4)==0x64010000);
    c.key(Key::B);c.prefs.local=true;c.openMiis();assert(c.mi.size()==2);
    c.key(Key::B);
    fs::remove(backup);
    fs::remove(C::config());fs::remove(C::coinFile());
    puts("PASS console name and Play Coins: missing and damaged files, limits, Korean, reapply, keyboard, touch and untouched bytes");
}
