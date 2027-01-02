// SPDX-License-Identifier: GPL-3.0-or-later
// The library as the Android app builds it: the check for new versions, and the pages that need manage.py left out.
static int asked=0, opened=0, answers=-1;
static int peel_update_check();
static void peel_update_open() { ++opened; }
#include <string>
static std::string scanned;
static void peel_folders_scanned(const char* report) { scanned=report; }
static int peel_folders_changed() { return 0; }
static int kms_upper(int*,int*) { return 0; }
#define main library_main
#include "library.cpp"
#undef main
#include <cassert>
#include <sys/stat.h>

static int peel_update_check() {
    int p[2];
    ++asked;
    if(pipe2(p,O_CLOEXEC))return -1;
    fcntl(p[0],F_SETFL,O_NONBLOCK);
    answers=p[1];
    return p[0];
}
static void answer(Updates& u,const string& line) {
    u.drain();
    assert(u.fd>=0); // nothing yet, and no child to wait for
    assert(write(answers,line.data(),line.size())==ssize_t(line.size()));
    close(answers);answers=-1;
    u.drain();
    assert(u.fd<0);
}
static void capture(const Catalog& c,const string& name) {
    for(auto tag:{"ko","en","zh-cn","zh-hant"}) {
        auto l=language(tag);
        View v(640,480,l.lang);
        if(c.updates.open)v.software(l,c.updates);
        else if(c.editing)v.settings(l,c.empty()?Item{}:c.games[c.index()],c.prefs,c.empty(),&c);
        else v.render(l,c);
        for(int i=0;i<2;i++) {
            std::ofstream out("android-"+name+"-"+tag+std::to_string(i)+".rgb",std::ios::binary);
            out.write((char*)v.panels[i].data(),640*480*4);
        }
    }
}

static void folders() {
    const auto top=fs::canonical(".")/"folders";
    fs::remove_all(top);
    const auto put=[&](const fs::path& file) {fs::create_directories((top/file).parent_path());std::ofstream(top/file)<<"x";};
    for(auto file:{"roms/3ds/Demo.3ds","roms/3ds/sub/Deep.cci","roms/3ds/.hidden.3ds","card/roms/3ds/Demo.3ds",
                   "내 게임/젤다 & 친구.3ds","내 게임/sub/b.3DSX","내 게임/note.txt","내 게임/.trash/c.3ds","내 게임/Android/data/app/d.3ds",
                   "내 게임/1/2/3/4/5/6/7/eight.3ds","내 게임/1/2/3/4/5/6/7/8/nine.3ds"})put(file);
    fs::create_directory_symlink(top/"내 게임",top/"link");
    fs::create_directory_symlink(top/"card",top/"내 게임/link");
    const fs::path list=PEEL_GAME_FOLDERS;
    fs::create_directories(list.parent_path());
    const auto read=[&](const string& lines) {
        std::ofstream(list)<<lines;
        vector<Item> items;
        GameFolders f(items);
        f.card(top/"roms/3ds","SD 1");f.card(top/"card/roms/3ds","SD 2");f.card(top/"none/roms/3ds","SD 2");
        f.added();
        std::map<string,string> found;
        for(auto& i:items)assert(found.emplace(i.source,i.file.string()).second);
        return found;
    };
    const string t=top.string(),mine=t+"/내 게임";
    // Without the file the sources are the ones of every other build.
    fs::remove(list);
    {
        vector<Item> items;
        GameFolders f(items);
        f.card(top/"roms/3ds","SD 1");f.added();
        assert(items.size()==2 && !GameFolders::incomplete && scanned=="card ok 2 "+t+"/roms/3ds\n");
    }
    auto all=read("\r\nrelative\n"+mine+"\r\n"+t+"/link\n"+t+"/roms\n");
    assert(all.size()==3+3+0);
    assert(all.at("SD 1  /  Demo.3ds")==t+"/roms/3ds/Demo.3ds" && all.at("SD 1  /  sub/Deep.cci")==t+"/roms/3ds/sub/Deep.cci" &&
           all.at("SD 2  /  Demo.3ds")==t+"/card/roms/3ds/Demo.3ds");
    for(auto name:{"/젤다 & 친구.3ds","/sub/b.3DSX","/1/2/3/4/5/6/7/eight.3ds"})assert(all.at(mine+name)==mine+name);
    assert(!GameFolders::incomplete); // a card without roms/3ds is no fault
    assert(scanned=="card ok 2 "+t+"/roms/3ds\ncard ok 1 "+t+"/card/roms/3ds\ncard none 0 "+t+"/none/roms/3ds\n"
           "own ok 3 "+mine+"\nown ok 3 "+t+"/link\nown ok 2 "+t+"/roms\n");
    all=read(t+"/gone\n"+mine+"\n");
    assert(all.size()==6 && GameFolders::incomplete && scanned.find("own missing 0 "+t+"/gone\n")!=string::npos);
    chmod((mine+"/sub").c_str(),0);
    if(access((mine+"/sub").c_str(),R_OK)) { // root can read everything
        all=read(mine+"\n");
        assert(all.size()==5 && GameFolders::incomplete && scanned.find("own part 2 "+mine)!=string::npos);
        chmod((mine+"/sub").c_str(),0755);chmod(mine.c_str(),0);
        all=read(mine+"\n");
        assert(all.size()==3 && GameFolders::incomplete && scanned.find("own unread 0 "+mine)!=string::npos);
        chmod(mine.c_str(),0755);
    } else chmod((mine+"/sub").c_str(),0755);
    fs::create_directories(top/"many");
    for(int i=0;i<30001;++i)std::ofstream(top/"many"/std::to_string(i));
    read(t+"/many\n");
    assert(GameFolders::incomplete && scanned.find("own part 0 "+t+"/many")!=string::npos);

    vector<Item> shown={{"Test.3ds","Test","/storage/emulated/0/Download/내 게임/Test.3ds"},{"probe.3dsx","Input","probe.3dsx",true}};
    std::ofstream("Test.3ds")<<"test";
    assert(GameFolders::own(shown[0].source) && !GameFolders::own("SD 1  /  Test.3ds") && !GameFolders::own("probe.3dsx"));
    assert(GameFolders::folder("/storage/ABCD-1234/3DS/a.3ds")=="/storage/ABCD-1234/3DS");
    assert(GameFolders::folder(string(fs::path(PEEL_DATA_ROOT).parent_path())+"/Download/내 게임/a.3ds")=="Download/내 게임");
    Catalog m(shown);
    capture(m,"folder");
    m.tools.show(&shown[0],m.slots);assert(m.tools.ownFolder && !m.tools.canTrash());
    m.tools.open=false;
    vector<Item> nothing;
    Catalog empty(nothing);
    capture(empty,"empty-warning");
    GameFolders::incomplete=false;
    capture(empty,"empty");
    empty.filter(Catalog::homebrews);capture(empty,"empty-homebrew");
    fs::remove_all(top);fs::remove(list);
    puts("PASS Android game folders: sources, links, duplicates, depth, missing, closed and very large folders, pages");
}

int main() {
    folders();
    const fs::path conf=fs::path(PEEL_DATA_ROOT)/"updates.conf";
    fs::create_directories(conf.parent_path());
    std::ofstream("VERSION")<<"0.3.5-beta1\n";
    {
        // The builds without a check have left check_on_start=off.
        peel::save(conf,{{"check_on_start","off"},{"prereleases","on"},{"channel","beta"}});
        Updates u;
        assert(u.startup && u.current=="v0.3.5-beta1");
        u.show();u.key(Key::DOWN);u.key(Key::A);
        assert(!u.startup && !Updates{}.startup && peel::read(conf).at("check_on_start")=="off");
        u.key(Key::RIGHT);
        assert(u.startup && Updates{}.startup && !asked);
    }
    vector<Item> games={{"Test.3ds","Test","SD 1  /  Test.3ds"},{"probe.3dsx","Input","probe.3dsx",true}};
    std::ofstream("Test.3ds")<<"test";
    Catalog m(games);
    auto& u=m.updates;
    for(string line:{"error network\n","error limit\n",""}) {
        u.start("check");assert(u.state==Updates::Checking);
        u.start("check");u.start("notes"); // one at a time, and only this
        answer(u,line);
        assert(u.state==Updates::Error && u.error==(line=="error limit\n"?"limit":"network"));
    }
    assert(asked==3);
    capture(m,"list"); // a failed check at the start stays silent
    u.show();assert(u.state==Updates::Idle);
    capture(m,"update-idle");
    u.tap(300,100);assert(asked==4 && u.state==Updates::Checking);
    answer(u,"error limit\n");capture(m,"update-busy");
    u.key(Key::A);answer(u,"current v0.3.5-beta1\n");
    assert(u.state==Updates::Latest && u.latest=="v0.3.5-beta1");
    capture(m,"update-latest");
    u.key(Key::A);answer(u,"available v0.3.10-beta12 31343342 -\n");
    assert(u.state==Updates::Available && u.latest=="v0.3.10-beta12" && u.digest=="-");
    u.key(Key::Y);u.tap(400,440);u.key(Key::X);
    assert(!u.canPreview() && !u.reading() && u.state==Updates::Available);
    u.key(Key::B);assert(!u.open && !opened);
    capture(m,"list-update");
    m.tap(550,440);assert(u.open && u.state==Updates::Available);
    capture(m,"update-available");
    u.tap(300,240);u.tap(300,360);assert(!opened && asked==6);
    u.key(Key::A);u.tap(550,440);assert(opened==2);
    u.key(Key::DOWN);capture(m,"update-start");
    u.key(Key::B);
    {
        // The library after a game.
        const fs::path told="peel-update";
        const int before=asked;
        const auto next=[&](const string& text) {std::ofstream(told)<<text;};
        next("available v0.3.10-beta12 31343342 -\nhttps://example.org/a.apk\n");
        {Updates n;n.resume(told);assert(n.state==Updates::Available && n.latest=="v0.3.10-beta12");}
        for(string line:{"current v0.3.5-beta1\n","error network\n"}) {next(line);Updates n;n.resume(told);assert(n.state==Updates::Idle);}
        assert(asked==before);
        fs::remove(told);
        {Updates n;n.resume(told);assert(asked==before+1 && n.state==Updates::Checking);close(answers);answers=-1;}
        {Updates n;n.startup=false;n.resume(told);assert(asked==before+1 && n.state==Updates::Idle);}
    }
    puts("PASS Android update check: old setting, every answer, silent start, no notes, link and switch");

    // Nothing of what follows may start the missing helper.
    using H=Catalog::Hub;
    assert(m.tabCount()==4);
    m.key(Key::L);assert(m.tab==Catalog::homebrews);
    m.key(Key::R);assert(m.tab==0 && m.index()==0);
    m.tap(m.tabX()+3*Catalog::tabStep+5,44);assert(m.tab==Catalog::homebrews);
    m.filter(0);
    m.key(Key::X);m.changePage(DISPLAY_MANAGE);assert(m.hub && m.tile==H::Diagnostics);
    capture(m,"hub");
    m.key(Key::DOWN);assert(m.tile==H::Details);
    m.key(Key::RIGHT);assert(m.tile==H::Diagnostics);
    m.key(Key::LEFT);assert(m.tile==H::Details);
    m.key(Key::UP);assert(m.tile==H::Diagnostics);
    m.key(Key::RIGHT);assert(m.tile==H::Console);
    m.key(Key::DOWN);assert(m.tile==H::Details);
    assert(H::hit(30,110)==H::Diagnostics && H::hit(230,110)==H::Console && H::hit(430,110)==-1);
    assert(H::hit(30,290)==H::Details && H::hit(230,290)==-1 && H::hit(430,290)==-1);
    m.key(Key::X);m.key(Key::SELECT);m.tap(200,440);m.tap(400,440);assert(m.hub && m.editing && !m.tools.open);
    auto& t=m.tools;
    m.tap(30,290);assert(t.open && !t.page && !t.busy() && t.count()==2 && t.notice.empty());
    capture(m,"details");
    m.key(Key::UP);assert(t.row==1);
    m.key(Key::R);assert(t.page==2 && t.count()==2);
    capture(m,"device");
    m.key(Key::L);assert(!t.page);
    m.key(Key::R);m.tap(300,110);assert(t.armed && !t.restart);m.key(Key::B);
    m.tap(300,172);assert(t.cal.active && !t.restart);
    t.cal=StickWizard{};t.open=false;
    for(int page:{1,3}) {t.show(&games[0],m.slots,page);assert(!t.page && !t.busy() && t.notice.empty());}
    t.run("status");assert(!t.busy() && t.notice=="error" && t.reason=="helper");
    capture(m,"missing"); // what anything that was overlooked would show
    t.open=false;
    m.openMiis();
    for(auto a:m.mi.actions)assert(a!=Catalog::MiiMenu::Resources);
    m.mi.page=Catalog::MiiMenu::Closed;
    m.editing=m.hub=false;

    auto& s=m.session;
    s.reason=139;s.show(SessionTools::Recovery,2);
    capture(m,"recovery");
    m.key(Key::DOWN);assert(s.row==4);
    m.key(Key::DOWN);assert(s.row==1); // neither a start without mods nor a report
    m.key(Key::UP);assert(s.row==4);
    m.key(Key::UP);assert(s.row==2);
    m.tap(300,79+3*58+10);assert(s.row==2);
    m.tap(300,79+10);assert(s.row==1);
    m.tap(300,79+2*58+10);assert(s.row==4);
    m.tap(300,79+2*58+10);assert(!s.page && !t.open);
    s.reason=73;s.show(SessionTools::Recovery,0);assert(s.row==1);
    s.show(SessionTools::Closed);

    // The checkpoint of an app that Android ended, and a save in the game after it.
    {
        fs::path game="Saved.3ds"; // an NCSD with one partition: only the title ID counts
        string rom(0x8000,'\0');
        rom.replace(0x100,4,"NCSD");rom[0x120]=0x20;rom[0x124]=0x10;
        rom.replace(0x4100,4,"NCCH");
        const unsigned char id[]={0,0x34,0x12,0,0,0,4,0};
        rom.replace(0x4118,8,(const char*)id,8);rom.replace(0x4108,8,(const char*)id,8);rom.replace(0x4150,10,"CTR-P-TEST");
        std::ofstream(game,std::ios::binary)<<rom;
        uint64_t title=0;banana::readProductCode(game,&title);
        assert(title==0x0004000000123400ULL);
        vector<Item> saved={{game,"Saved","SD 1  /  Saved.3ds"},games[1]};
        Catalog k(saved);
        slot_info mark{};
        assert(slot_rescue_info(&mark,&k.slots,1));
        fs::create_directories(mark.dir);std::ofstream(mark.path)<<"state";
        const fs::path sd=fs::path(PEEL_DATA_ROOT)/"save/Azahar/sdmc/Nintendo 3DS"/string(32,'0')/string(32,'0');
        const fs::path saves[]={sd/"title/00040000/00123400/data/00000001/main",sd/"extdata/00000000/00001234/user/file",
                                sd/"title/00040000/00999900/data/00000001/main"}; // the last is another game's
        const auto at=fs::last_write_time(mark.path);
        using namespace std::chrono_literals;
        for(int i=0;i<3;i++) {
            fs::create_directories(saves[i].parent_path());std::ofstream(saves[i])<<"save";
            fs::last_write_time(saves[i],at-1s);
            k.launch=false;k.askLaunch();
            assert(!k.launch && k.session.page==SessionTools::Continue && k.session.emergency && k.session.rescueMode==1);
            if(!i)capture(k,"auto-save");
            k.session.show(SessionTools::Closed);
            fs::last_write_time(saves[i],at+1s);
            k.launch=false;k.askLaunch();
            assert(k.launch==(i<2) && k.session.emergency==(i==2) && fs::exists(mark.path));
            k.session.show(SessionTools::Closed);
            fs::remove(saves[i]);
        }
        // A quick state from a session after it goes first, but never by itself.
        slot_info quick{};
        assert(slot_quick_info(&quick,&k.slots,0));
        fs::create_directories(quick.dir);std::ofstream(quick.path)<<"state";
        for(const char* mode:{"on","auto"})for(int newer=0;newer<2;newer++) {
            k.prefs.game["peel_quick_resume"]=mode;
            fs::last_write_time(quick.path,newer?at+1s:at-1s);
            k.launch=false;k.askLaunch();
            assert(!k.launch && k.session.page==SessionTools::Continue && k.session.count()==3 && k.session.row==newer);
            k.session.show(SessionTools::Closed);
        }
        k.prefs.game.erase("peel_quick_resume");fs::remove(quick.path);
        k.launch=false;
        fs::remove(mark.path);
        puts("PASS Android checkpoint: offered with neutral words, never over a later save in the game");
    }

    std::ofstream(fs::path(PEEL_DATA_ROOT)/"cheat.txt");
    fs::create_directories(peel::cheats::stateDir);
    std::ofstream(peel::cheats::stateDir/"0004000000123400.state")<<"on";
    assert(!peel::cheats::syncBeforeLaunch("0004000000123400",true,false));
    assert(!fs::exists(peel::cheats::stateDir/"0004000000123400.err"));

    std::ofstream("Pack.cia")<<"test";
    auto mixed=games;
    mixed.push_back({"Pack.cia","Pack","SD 1  /  Pack.cia"});
    Catalog c(mixed);
    assert(c.tabCount()==5);
    c.key(Key::L);assert(c.installing() && c.package());
    capture(c,"cia");
    for(auto k:{Key::A,Key::START,Key::MENU})c.key(k);
    c.tap(300,110);c.tap(500,440);
    assert(c.installing() && !c.tools.open && !c.launch && !c.editing);
    c.key(Key::R);assert(c.tab==0 && !c.package());
    vector<Item> only={mixed[2]};
    Catalog o(only);assert(o.installing());
    o.key(Key::A);assert(!o.tools.open && !o.launch);
    puts("PASS Android library without manage.py: tabs, CIA files, Manage, details, device, Mii, recovery and launch");
}
