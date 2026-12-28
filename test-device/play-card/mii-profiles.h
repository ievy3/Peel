// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_paths.h"
#include <algorithm>
#include <array>
#include <codecvt>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <fcntl.h>
#include <locale>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace peel::mii {
using Record = std::array<unsigned char,92>;
struct Profile { std::string id,name; Record bytes; };
using List = std::vector<Profile>;

inline std::string label(const Record& record) {
    std::u16string s;
    for(int i=26;i<46;i+=2) {
        char16_t c=record[i]|(record[i+1]<<8);
        if(!c)break;
        if(c<32 || (c>=0xd800 && c<=0xdfff) || c==0xffff)return {};
        s+=c;
    }
    return std::wstring_convert<std::codecvt_utf8_utf16<char16_t>,char16_t>{}.to_bytes(s);
}

inline bool setName(Record& out,const std::string& name) {
    std::wstring_convert<std::codecvt_utf8_utf16<char16_t>,char16_t> codec;
    std::u16string s;
    try { s=codec.from_bytes(name); }
    catch(const std::range_error&) {return false;}
    if(s.empty() || s.size()>10 || codec.converted()!=name.size())return false;
    auto next=out;
    std::fill(next.begin()+26,next.begin()+46,0);
    for(size_t i=0;i<s.size();i++){
        next[26+i*2]=s[i]&255;
        next[27+i*2]=s[i]>>8;
    }
    if(label(next)!=name)return false;
    out=next;
    return true;
}

// Only the personal Mii table is read. Never create or update console extdata.
inline unsigned short crc16(const unsigned char* data,size_t n) {
    unsigned short crc=0;
    for(size_t i=0;i<n;i++){
        crc^=data[i]<<8;
        for(int j=0;j<8;j++)crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return crc;
}
inline List readList(const char* file) {
    List list;
    int fd=open(file,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(fd<0)return list;
    struct stat st{};
    std::vector<unsigned char> table(0xc820);
    bool ok=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_size>=(off_t)table.size();
    for(size_t at=0;ok && at<table.size();){
        auto got=read(fd,table.data()+at,table.size()-at);
        if(got<=0)ok=false;else at+=size_t(got);
    }
    ok=ok && !memcmp(table.data(),"CFOG",4) && crc16(table.data(),table.size())==0;
    close(fd);
    if(!ok)return list;
    for(int i=0;i<100;i++){
        Record r;
        memcpy(r.data(),table.data()+8+i*r.size(),r.size());
        if(r[0]!=3 || !(r[12]|r[13]|r[14]|r[15]) || r[46]>128 || r[47]>128)continue;
        auto name=label(r);
        if(name.empty())continue;
        char id[9];
        snprintf(id,sizeof id,"%02x%02x%02x%02x",r[12],r[13],r[14],r[15]);
        if(std::none_of(list.begin(),list.end(),[&](auto& p){return p.id==id;}))
            list.push_back({id,name,r});
    }
    return list;
}
inline List saved() {
    const std::string root=access(PEEL_LEGACY_ROOT "/save",F_OK)==0?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save";
    return readList((root+"/Azahar/nand/data/00000000000000000000000000000000"
                     "/extdata/00048000/F000000B/user/CFL_DB.dat").c_str());
}
inline List profiles() {
    auto list=saved();
    const char* sources[]={PEEL_DATA_ROOT "/mii/CFL_DB.dat",
#ifndef PEEL_DUOLITE
        "/run/sd2/peel/mii/CFL_DB.dat",
#endif
    };
    for(auto file:sources) {
        for(auto& extra:readList(file)) {
            if(std::none_of(list.begin(),list.end(),[&](auto& p){return p.id==extra.id;}))
                list.push_back(std::move(extra));
            if(list.size()>=100)return list;
        }
    }
    return list;
}
} // namespace peel::mii
