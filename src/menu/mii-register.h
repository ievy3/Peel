// SPDX-License-Identifier: GPL-3.0-or-later
// Registers the built-in Mii as the console's own one, only while the console has none.
// Some games look for it in the shared list and never open the Mii selector (#121).
#pragma once
#include "mii-profiles.h"
#include <cerrno>
#include <cstdint>

namespace peel::mii {
using Bytes = std::vector<unsigned char>;
// CFL_DB.dat has a fixed size: 100 own Miis, 3000 met ones and 100 invitations.
// Both checksums are big-endian. The layout matches empty lists made by games.
inline constexpr size_t listBytes=0x4BD20, listOwn=8, listMet=0x23F8, listCrc=0xC81E,
                        listInvited=0xC820, listInvitedCrc=0xE4BE;

inline void sealList(Bytes& d) {
    auto put=[&](size_t from,size_t at){
        auto crc=crc16(d.data()+from,at-from);
        d[at]=crc>>8;d[at+1]=crc&255;
    };
    put(0,listCrc);put(listInvited,listInvitedCrc);
}
inline Bytes emptyList() {
    Bytes d(listBytes);
    memcpy(d.data(),"CFOG\0\1\0\0",8);
    memcpy(d.data()+listMet,"CFHE\xff\xff\xff\xff",8);
    // A free node of the met list: no ID, no address and both links 0x7FFF.
    for(size_t i=0;i<3000;i++)memcpy(d.data()+listMet+8+i*14+10,"\xff\x7f\xff\x7f",4);
    memcpy(d.data()+listInvited,"CFRA",4);
    sealList(d);
    return d;
}

// Reads a regular file of exactly this size. Otherwise errno tells a missing file from a bad one.
// With settle, what was read is also on the card.
inline bool readExact(const std::string& file,size_t bytes,Bytes& out,bool settle=false) {
    int fd=open(file.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0)return false;
    struct stat st{};
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size==off_t(bytes);
    out.assign(bytes,0);
    for(size_t at=0;ok && at<bytes;) {
        auto got=read(fd,out.data()+at,bytes-at);
        if(got<=0)ok=false;else at+=size_t(got);
    }
    if(ok && settle && fsync(fd))ok=false;
    close(fd);
    errno=EIO;
    return ok;
}

inline std::array<unsigned char,32> sha256(const unsigned char* data,size_t n) {
    static constexpr uint32_t k[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    Bytes m(data,data+n);
    m.push_back(0x80);
    while(m.size()%64!=56)m.push_back(0);
    for(int i=8;i--;)m.push_back((uint64_t(n)*8)>>(i*8));
    auto turn=[](uint32_t v,int by){return v>>by|v<<(32-by);};
    for(size_t at=0;at<m.size();at+=64) {
        uint32_t w[64],s[8];
        for(int i=0;i<16;i++) {
            auto p=m.data()+at+i*4;
            w[i]=uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];
        }
        for(int i=16;i<64;i++)
            w[i]=w[i-16]+w[i-7]+(turn(w[i-15],7)^turn(w[i-15],18)^w[i-15]>>3)+
                 (turn(w[i-2],17)^turn(w[i-2],19)^w[i-2]>>10);
        std::copy(h,h+8,s);
        for(int i=0;i<64;i++) {
            uint32_t a=s[7]+(turn(s[4],6)^turn(s[4],11)^turn(s[4],25))+((s[4]&s[5])^(~s[4]&s[6]))+k[i]+w[i];
            uint32_t b=(turn(s[0],2)^turn(s[0],13)^turn(s[0],22))+((s[0]&s[1])^(s[0]&s[2])^(s[1]&s[2]));
            std::copy_backward(s,s+7,s+8);
            s[4]+=a;s[0]=a+b;
        }
        for(int i=0;i<8;i++)h[i]+=s[i];
    }
    std::array<unsigned char,32> out;
    for(int i=0;i<32;i++)out[i]=h[i/4]>>(24-i%4*8);
    return out;
}

// A console only edits Miis that carry its own system ID, so take the one the core answers
// with: the end of a SHA-256 over the unique ID in its config and a zero salt. Both files
// must be on the card first. A new ID after a power cut would make the Mii a foreign one.
inline bool consoleIdentity(const std::string& azahar,const std::string& data,Record& r) {
    Bytes d,mac;
    if(!readExact(data+"/sysdata/00010017/00000000/config",0x8000,d,true))return false;
    auto le=[&](size_t at,int n){uint32_t v=0;while(n--)v=v<<8|d[at+n];return v;};
    unsigned count=le(0,2);
    size_t id=0;
    if(count>1479)return false;
    for(unsigned i=0;i<count;i++) {
        size_t at=4+i*12;
        if(le(at,4)!=0x00090001)continue;
        size_t offset=le(at+4,4);
        if(id || le(at+8,2)!=8 || offset<0x455C || offset>d.size()-8)return false;
        id=offset;
    }
    unsigned char seed[12]{};
    if(!id)return false;
    memcpy(seed,d.data()+id,8);
    if(std::all_of(seed,seed+8,[](auto c){return !c;}))return false;
    auto hash=sha256(seed,sizeof seed);
    if(!readExact(azahar+"/sysdata/mac.txt",17,mac,true))return false;
    unsigned char address[6]{};
    for(int i=0;i<17;i++) {
        if(i%3==2){if(mac[i]!=':')return false;continue;}
        auto digit=strchr("0123456789ABCDEF",mac[i]);
        if(!mac[i] || !digit)return false;
        int v=int(digit-"0123456789ABCDEF");
        address[i/3]=i%3?address[i/3]|v:v<<4;
    }
    memcpy(r.data()+4,hash.data()+24,8);
    memcpy(r.data()+16,address,6);
    return true;
}

struct Registration { bool added; const char* note; }; // No note: the console already has a Mii.
// Call this after the core has loaded a title and before its first frame. The core has made
// its NAND files by then. It makes gamecoin.dat only together with the folder, so an absent
// folder stays absent. Only a missing list or an exact empty one is written, so there is
// nothing of the player's to lose. Any doubt leaves everything as it was.
inline Registration registerBuiltIn(const std::string& save,const char* name) {
    const std::string azahar=save+"/Azahar",data=azahar+"/nand/data/00000000000000000000000000000000",
        folder=data+"/extdata/00048000/F000000B",file=folder+"/user/CFL_DB.dat";
    struct stat st{};
    if(lstat((folder+"/user").c_str(),&st) || !S_ISDIR(st.st_mode))return {false,"no shared folder"};
    auto list=emptyList();
    Bytes old;
    errno=0;
    if(readExact(file,listBytes,old)) {
        if(std::any_of(old.begin()+listOwn,old.begin()+listMet,[](auto c){return c;}))return {false,nullptr};
        if(old!=list)return {false,"left alone, not the empty list"};
    }else if(errno!=ENOENT)return {false,"left alone, unreadable list"};
    // The system restores the main list from this copy. It may hold the player's Miis.
    errno=0;
    if(readExact(folder+"/user/CFL_OldDB.dat",listBytes,old)?old!=list:errno!=ENOENT)
        return {false,"left alone, the repair copy is in use"};
    auto r=builtIn();
    if(name && *name)setName(r,name);
    if(!consoleIdentity(azahar,data,r))return {false,"no console identity"};
    memcpy(list.data()+listOwn,r.data(),r.size());
    sealList(list);
    // Outside the folder that games see, on the same card. A later start reuses a leftover.
    const auto temp=folder+"/mii.tmp";
    int fd=open(temp.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0644);
    if(fd<0)return {false,"could not write"};
    bool ok=true;
    for(size_t at=0;ok && at<list.size();) {
        auto put=write(fd,list.data()+at,list.size()-at);
        if(put<=0)ok=false;else at+=size_t(put);
    }
    if(fsync(fd))ok=false;
    if(close(fd))ok=false;
    if(ok && !rename(temp.c_str(),file.c_str()))return {true,"added the built-in Mii"};
    unlink(temp.c_str());
    return {false,"could not write"};
}
} // namespace peel::mii
