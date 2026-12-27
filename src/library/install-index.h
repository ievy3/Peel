#include "include/peel_paths.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Read just the title metadata for the visible page. This is an advisory label.
// The install worker independently rechecks the entire package and installed versions.
struct InstallInfo {
    enum Kind { Unknown, Base, Update, AddOn } kind=Unknown;
    string id;
    int version=-1, current=-1;
    bool encrypted=false;

    static unsigned le(const unsigned char *p) {
        return unsigned(p[0]) | unsigned(p[1])<<8 | unsigned(p[2])<<16 | unsigned(p[3])<<24;
    }
    static uint64_t align64(uint64_t n) {return (n+63)&~uint64_t(63);}
    static int metadata(std::ifstream& in,uint64_t offset,uint64_t size,string& title,int& chunks) {
        unsigned char sig[4],body[160];
        in.seekg(offset);
        if(!in.read((char*)sig,4) || sig[0] || sig[1]!=1 || sig[2] || sig[3]>5) return -1;
        const unsigned start[]={0x240,0x140,0x80};
        unsigned base=start[sig[3]%3];
        in.seekg(offset+base);
        if(!in.read((char*)body,sizeof body)) return -1;
        chunks=body[158]*256+body[159];
        if(!chunks || base+0x9c4+48u*chunks>size) return -1;
        char hex[17];
        for(int i=0;i<8;i++) snprintf(hex+2*i,3,"%02x",body[76+i]);
        title=hex;
        in.seekg(offset+base+0x9c4);
        return body[156]*256+body[157];
    }
    static fs::path titlesRoot() {
        std::error_code ec;
        fs::path root=fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save";
        string zero(32,'0');
        return root/"Azahar/sdmc/Nintendo 3DS"/zero/zero/"title";
    }
    static InstallInfo read(const fs::path& path,const fs::path& root=titlesRoot()) {
        InstallInfo v;
        std::error_code ec;
        if(!fs::is_regular_file(fs::symlink_status(path,ec))) return {};
        auto size=fs::file_size(path,ec);
        if(ec) return {};
        std::ifstream in(path,std::ios::binary);
        unsigned char header[0x2020];
        if(!in.read((char*)header,sizeof header) || le(header)!=sizeof header) return {};
        auto cert=le(header+8),ticket=le(header+12),tmd=le(header+16);
        uint64_t start=align64(sizeof header)+align64(cert)+align64(ticket);
        if(!cert || !ticket || !tmd || tmd>4194304 || start+tmd>size) return {};
        int count=0;
        v.version=metadata(in,start,tmd,v.id,count);
        if(v.version<0) return {};
        auto group=v.id.substr(0,8);
        v.kind=group=="00040000"?Base:group=="0004000e"?Update:group=="0004008c"?AddOn:Unknown;
        uint64_t bytes=le(header+24)|(uint64_t(le(header+28))<<32);
        if(!bytes || align64(start+tmd)>size || bytes>size-align64(start+tmd)) return {};
        uint64_t left=bytes;
        for(int i=0;i<count;i++) {
            unsigned char chunk[48];
            if(!in.read((char*)chunk,sizeof chunk))return {};
            int index=chunk[4]*256+chunk[5];
            if(!(header[32+index/8]&(128>>(index%8))))continue;
            uint64_t length=0;
            for(int j=8;j<16;j++)length=length*256+chunk[j];
            if(length>left)return {};
            left-=length;
            if(chunk[7]&1)v.encrypted=true;
        }
        if(left)return {};
        if(v.kind==Unknown)return v;
        auto dir=root/group/v.id.substr(8)/"content";
        if(fs::canonical(dir,ec)!=dir || ec) return v;
        for(fs::directory_iterator it(dir,fs::directory_options::skip_permission_denied,ec),end;
            !ec && it!=end;it.increment(ec)) {
            auto file=it->path();
            if(file.extension()!=".tmd" || !fs::is_regular_file(it->symlink_status(ec))) continue;
            auto length=it->file_size(ec);
            if(ec || length>4194304) continue;
            std::ifstream installed(file,std::ios::binary);
            string title;
            int n=metadata(installed,0,length,title,count);
            if(title==v.id)v.current=std::max(v.current,n);
        }
        return v;
    }
};
