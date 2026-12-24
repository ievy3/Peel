// SPDX-License-Identifier: GPL-3.0-or-later
#include "mii-profiles.h"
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

int main() {
    using namespace peel::mii;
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
