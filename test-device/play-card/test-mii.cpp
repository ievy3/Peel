// SPDX-License-Identifier: GPL-3.0-or-later
#include "mii-register.h"
#include <cassert>
#include <fstream>
#include <filesystem>
#include "keyboard.h"

static int chosen;
static int choose(const char* const* names,int n,int cancel,unsigned initial) {
    assert(n==2 && !strcmp(names[0],"Local") && !strcmp(names[1],"Test"));
    assert(cancel==1 && initial==1);
    return chosen;
}

static void test_register() {
    using namespace peel::mii;
    namespace fs=std::filesystem;
    const std::string save="data/peel/register",azahar=save+"/Azahar",
        data=azahar+"/nand/data/00000000000000000000000000000000",
        folder=data+"/extdata/00048000/F000000B",user=folder+"/user",file=user+"/CFL_DB.dat";
    auto raw=[](const std::string& f){
        if(fs::is_directory(f))return std::string();
        std::ifstream in(f,std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in),{});
    };
    auto put=[](const std::string& f,const auto& d){
        fs::create_directories(fs::path(f).parent_path());
        std::ofstream(f,std::ios::binary).write(reinterpret_cast<const char*>(d.data()),d.size());
    };
    auto hex=[](auto from,int n){std::string s;char c[3];while(n--){snprintf(c,3,"%02x",*from++);s+=c;}return s;};
    const unsigned char abc[]={'a','b','c'};
    auto digest=sha256(abc,3);
    assert(hex(digest.begin(),32)=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    // The two sums of an empty list, as seen in lists made by a game.
    const auto empty=emptyList();
    assert(empty.size()==310560 && hex(empty.begin()+0xC81E,2)=="6308" && hex(empty.begin()+0xE4BE,2)=="4f53");
        int run=0;
    // Nothing may change, not even a leftover temporary file.
    auto refuse=[&](const char* why){
        auto before=raw(file);bool there=fs::exists(fs::symlink_status(file));
        auto done=registerBuiltIn(save,"");
        run++;
        assert(!done.added && (why?done.note && strstr(done.note,why):!done.note));
        assert(there==fs::exists(fs::symlink_status(file)) && raw(file)==before);
        if(fs::exists(folder))for(auto& e:fs::directory_iterator(folder))assert(e.path().filename()=="user");
    };
    refuse("folder");assert(!fs::exists(save));
    fs::create_directories(user);
    refuse("identity");
    std::string config(0x8000,'\0');
    auto le=[&](size_t at,unsigned v,int n){for(int i=0;i<n;i++)config[at+i]=char(v>>(i*8));};
    le(0,2,2);le(2,0x455C,2);
    le(4,0x00050005,4);le(8,0x455C,4);le(12,0x20,2);
    le(16,0x00090001,4);le(20,0x457C,4);le(24,8,2);
    for(int i=0;i<8;i++)config[0x457C+i]=char(i+1);
    const std::string configFile=data+"/sysdata/00010017/00000000/config",macFile=azahar+"/sysdata/mac.txt",
        mac="40:F4:07:0A:BC:01";
    put(configFile,config);
    refuse("identity");
    for(std::string bad:{"40:F4:07:0A:BC:0","40-F4-07-0A-BC-01","40:F4:07:0a:BC:01","40:F4:07:0A:BC:01\n"}){put(macFile,bad);refuse("identity");}
    put(macFile,mac);
    auto broken=config;broken[24]=4;put(configFile,broken);refuse("identity");
    broken=config;broken[20]=char(0xff);broken[21]=char(0x7f);put(configFile,broken);refuse("identity");
    broken=config;broken.replace(0x457C,8,8,'\0');put(configFile,broken);refuse("identity");
    broken=config;broken[1]=char(0xff);put(configFile,broken);refuse("identity");
    put(configFile,config);
    // Only the repair copy, a short, long, damaged or unknown list, a link and a folder.
    // A repair copy with anything in it may hold the player's Miis.
    const auto copy=user+"/CFL_OldDB.dat";
    auto bad=empty;bad[8+12]=0x90;sealList(bad);
    put(copy,bad);refuse("repair copy");put(file,empty);refuse("repair copy");
    put(copy,Bytes{});refuse("repair copy");fs::remove(copy);
    bad=empty;bad.pop_back();put(file,bad);refuse("unreadable");
    bad=empty;bad.push_back(0);put(file,bad);refuse("unreadable");
    put(file,Bytes{});refuse("unreadable");
    for(size_t at:{size_t(5),size_t(0x2400),size_t(0xC81E),size_t(0xC900),size_t(0xE4BE)}){bad=empty;bad[at]^=1;put(file,bad);refuse("not the empty");}
    bad=empty;bad[5]=2;sealList(bad);put(file,bad);refuse("not the empty");
    // Met Miis and invitations are the player's too.
    for(size_t at:{size_t(0x2400),size_t(0xE4C0),size_t(0xC88C)}){bad=empty;bad[at]=5;sealList(bad);put(file,bad);refuse("not the empty");}
    fs::remove(file);put(save+"/elsewhere",empty);
    fs::create_symlink(fs::absolute(save+"/elsewhere"),file);refuse("unreadable");
    fs::remove(file);fs::create_directory(file);refuse("unreadable");fs::remove(file);
    // One own Mii anywhere, even one Peel cannot read, belongs to the player.
    for(int slot:{0,57,99}){bad=empty;bad[8+slot*92+12]=0x90;sealList(bad);put(file,bad);refuse(nullptr);}
    fs::remove(file);
    auto check=[&](const Bytes& from,const char* name,const char* shown){
        auto done=registerBuiltIn(save,name);
        assert(done.added && done.note);
        auto text=raw(file);
        Bytes now(text.begin(),text.end());
        Record r;memcpy(r.data(),now.data()+8,92);
        assert(label(r)==shown && r[0]==3 && !(r[1]&~1) && r[3]==0x30 && (r[12]&0x80) && (r[25]&0x40));
        assert(hex(r.begin()+16,6)=="40f4070abc01" && hex(r.begin()+4,8)=="458641896341472a");
        assert(isBuiltIn(r) && readList(file.c_str()).empty());
        // Nothing else moved.
        std::fill(now.begin()+8,now.begin()+100,0);sealList(now);
        assert(now==from);
        refuse(nullptr);
        // Changed in Mii Maker, it is a normal profile.
        now.assign(text.begin(),text.end());now[8+48]^=2;sealList(now);put(file,now);
        assert(readList(file.c_str()).size()==1);
    };
    check(empty,"","Peel");
    fs::remove(file);check(empty,"테스트","테스트");
    fs::remove(file);check(empty,"12345678901","Peel");
    // An empty list made by a game, an empty repair copy and a leftover of an earlier write.
    put(file,empty);put(copy,empty);put(folder+"/mii.tmp",std::string(400000,'x'));
    check(empty,"","Peel");
    assert(!fs::exists(folder+"/mii.tmp"));
    fs::remove(file);fs::create_directory(folder+"/mii.tmp");
    assert(!registerBuiltIn(save,"").added && !fs::exists(file));
    fs::remove_all(save);
    printf("PASS built-in Mii registration, %d untouched cases\n",run);
}

int main() {
    using namespace peel::mii;
    test_register();
    Record standard{};
    standard[0]=3;
    standard[12]=1;
    assert(setName(standard,"테스트"));
    assert(label(standard)=="테스트");
    assert(!setName(standard,""));
    assert(!setName(standard,"12345678901"));
    assert(!setName(standard,"\xff"));
    assert(label(standard)=="테스트");
    Record r=standard;
    r[12]=0x14;
    assert(setName(r,"Test"));
    std::vector<unsigned char> data(0xc820);
    memcpy(data.data(),"CFOG",4);
    auto file="data/peel/mii/CFL_DB.dat";
    auto publish=[&]{
        std::ofstream out(file,std::ios::binary);
        out.write(reinterpret_cast<const char*>(data.data()),data.size());
        assert(out.good());
    };
    auto seal=[&]{
        auto crc=crc16(data.data(),data.size()-2);
        data[data.size()-2]=crc>>8;data.back()=crc&255;
        publish();
    };
    memcpy(data.data()+8+99*92,r.data(),92);
    seal();
    assert(readList(file).size()==1);
    data[20]^=1;
    publish();
    assert(readList(file).empty());
    data[20]^=1;
    memcpy(data.data()+8,r.data(),92);
    seal();
    assert(readList(file).size()==1);
    setenv("PEEL_MII_NAME","Local",1);
    setenv("PEEL_MII","ask",1);
    auto run=[&]{
        auto out=standard;
        int rc=mii_choose(out.data(),out.size(),1,1,choose);
        return std::make_pair(rc,label(out));
    };
    chosen=1;assert(run()==std::make_pair(0,std::string("Test")));
    chosen=-1;assert(run()==std::make_pair(1,label(standard)));
    chosen=0;assert(run()==std::make_pair(0,std::string("Local")));
    setenv("PEEL_MII","14000000",1);
    assert(run().second=="Test");
    auto nand="data/peel/save/Azahar/nand/data/00000000000000000000000000000000"
              "/extdata/00048000/F000000B/user/CFL_DB.dat";
    std::filesystem::create_directories(std::filesystem::path(nand).parent_path());
    file=nand;
    auto personal=r;
    assert(setName(personal,"Made here"));
    memcpy(data.data()+8,personal.data(),92);seal();
    assert(profiles().size()==1 && profiles().front().name=="Made here");
    unsetenv("PEEL_MII");
    assert(run().second=="Made here");
    setenv("PEEL_MII","default",1);assert(run().second=="Local");
    setenv("PEEL_MII","auto",1);assert(run().second=="Made here");
    data[21]^=1;publish();
    assert(run().second=="Local" && profiles().front().name=="Test");
    unlink(nand);
    file="data/peel/mii/CFL_DB.dat";
    setenv("PEEL_MII","14000000",1);
    data.resize(128);publish();
    assert(readList(file).empty() && run().second=="Local");
    unlink(file);
    puts("PASS Mii profile validation, selection, cancellation and fallback");
}
