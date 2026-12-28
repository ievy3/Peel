// SPDX-License-Identifier: GPL-3.0-or-later
// Console name and Play Coins (#55). The emulator keeps both in its NAND folder and reads them when
// a game starts. The library only runs between games, so it edits the files directly.
#pragma once
#include "include/peel_paths.h"
#include "settings.h"
namespace peel {
struct ConsoleInfo {
    static constexpr int nameLimit=10, coinLimit=300;
    static constexpr const char* original="AZAHAR";
    static constexpr const char* nameKey="console";  // game keys are 64-bit hashes
    string name;
    int coins=-1;
    static fs::path nand() {
        error_code ec;
        fs::path dir=fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save";
        return dir/"Azahar/nand/data/00000000000000000000000000000000";
    }
    static fs::path config() {return nand()/"sysdata/00010017/00000000/config";}
    static fs::path coinFile() {return nand()/"extdata/00048000/F000000B/user/gamecoin.dat";}

    static bool load(const fs::path& file,size_t bytes,string& data) {
        std::ifstream in(file,std::ios::binary);
        data.assign(bytes+1,'\0');
        in.read(data.data(),std::streamsize(data.size()));
        data.resize(size_t(in.gcount()));
        return data.size()==bytes;
    }
    // Same folder, then rename: a power cut leaves either the old or the new file.
    static bool store(const fs::path& file,const string& data) {
        string path=file.string()+".XXXXXX";
        int fd=mkstemp(path.data());
        if(fd<0)return false;
        bool ok=::write(fd,data.data(),data.size())==ssize_t(data.size()) && fsync(fd)==0;
        if(::close(fd)!=0)ok=false;
        if(ok && ::rename(path.c_str(),file.c_str())==0)return true;
        ::unlink(path.c_str());
        return false;
    }
    static unsigned le(const string& d,size_t at,int bytes) {
        unsigned v=0;
        for(int i=bytes;i--;)v=v<<8|static_cast<unsigned char>(d[at+i]);
        return v;
    }
    // config: u16 count, u16 data offset, then 12-byte entries (id, offset, u16 size, u16 flags).
    // The name block holds ten UTF-16 units and two words. Returns 0 for anything unexpected.
    static size_t nameOffset(const string& d) {
        if(d.size()!=0x8000)return 0;
        unsigned count=le(d,0,2);
        if(count>1479)return 0;
        for(unsigned i=0;i<count;i++) {
            size_t at=4+i*12;
            if(le(d,at,4)!=0x000A0000)continue;
            size_t offset=le(d,at+4,4);
            return le(d,at+8,2)==0x1C && offset>=0x455C && offset<=d.size()-0x1C?offset:0;
        }
        return 0;
    }
    static bool utf16(const string& text,std::u16string& out) {
        out.clear();
        for(size_t i=0;i<text.size();) {
            unsigned char c=text[i++];
            int more=c<0x80?0:(c&0xe0)==0xc0?1:(c&0xf0)==0xe0?2:(c&0xf8)==0xf0?3:-1;
            if(more<0)return false;
            char32_t v=more?c&(0x3f>>more):c;
            for(;more;--more) {
                if(i>=text.size() || (text[i]&0xc0)!=0x80)return false;
                v=v<<6|(text[i++]&0x3f);
            }
            if(v<0x20 || v==0x7f || v>0xffff || (v>=0xd800 && v<0xe000))return false;
            out+=char16_t(v);
        }
        return !out.empty() && out.size()<=size_t(nameLimit);
    }
    static string utf8(const string& d,size_t at) {
        string s;
        for(int i=0;i<nameLimit;i++) {
            unsigned c=le(d,at+i*2,2);
            if(!c)break;
            if(c<0x80)s+=char(c);
            else if(c<0x800){s+=char(0xc0|c>>6);s+=char(0x80|(c&0x3f));}
            else if(c>=0xd800 && c<0xe000)s+='?';
            else {s+=char(0xe0|c>>12);s+=char(0x80|(c>>6&0x3f));s+=char(0x80|(c&0x3f));}
        }
        return s;
    }
    static string trim(string s) {
        auto last=s.find_last_not_of(" \t");
        if(last==string::npos)return {};
        s.erase(last+1);s.erase(0,s.find_first_not_of(" \t"));
        return s;
    }
    static bool writeName(const string& text) {
        std::u16string units;
        string d;
        if(!utf16(text,units) || !load(config(),0x8000,d))return false;
        size_t at=nameOffset(d);
        if(!at)return false;
        string next=d;
        for(int i=0;i<nameLimit;i++) {
            unsigned c=size_t(i)<units.size()?units[i]:0;
            next[at+i*2]=char(c&255);next[at+i*2+1]=char(c>>8);
        }
        return next==d || store(config(),next);
    }
    void read() {
        string d;
        name.clear();coins=-1;
        if(load(config(),0x8000,d))if(size_t at=nameOffset(d))name=utf8(d,at);
        if(load(coinFile(),20,d) && le(d,0,4)==0x4F00)coins=int(le(d,4,2));
    }
    // The chosen name is also kept outside the NAND. Resuming a saved state brings back the name
    // from that state, so apply() writes the choice again before each launch.
    bool setName(string text,bool restore) {
        std::u16string units;
        text=restore?string(original):trim(text);
        if(!utf16(text,units) || !writeName(text))return false;
        bool kept=saveName(nameKey,text,restore);
        read();
        return kept;
    }
    static void apply() {
        string chosen;
        try{chosen=displayName(peel::read(namesPath),nameKey);}catch(...){}
        if(!chosen.empty() && !writeName(chosen))std::fprintf(stderr,"Peel: console name not applied\n");
    }
    // Short CFG blocks live inside the table entry, not at an offset.
    static size_t location(const string& d) {
        if(d.size()!=0x8000 || le(d,0,2)>1479)return 0;
        size_t found=0;
        for(unsigned i=0;i<le(d,0,2);i++){
            size_t at=4+i*12;
            if(le(d,at,4)!=0xb0000)continue;
            if(found || le(d,at+8,2)!=4 || !(le(d,at+10,2)&4))return 0;
            found=at+4;
        }
        return found;
    }
    static bool getLocation(int& country,int& region) {
        string d;
        if(!load(config(),0x8000,d))return false;
        auto off=location(d);
        if(!off)return false;
        country=le(d,off+3,1);region=le(d,off+2,1);
        return true;
    }
    static bool setLocation(int country,int region,int oldCountry,int oldRegion) {
        string d;
        if(country<1 || country>186 || region<0 || region>255 || !load(config(),0x8000,d))return false;
        auto off=location(d);
        if(!off || int(le(d,off+3,1))!=oldCountry || int(le(d,off+2,1))!=oldRegion)return false;
        if(country==oldCountry && region==oldRegion)return true;
        auto backup=config().string()+".before-location";
        string original;
        if(!load(backup,0x8000,original)) {
            std::error_code ec;
            if(fs::exists(fs::symlink_status(backup,ec)) || !store(backup,d))return false;
        }
        d[off+3]=char(country);d[off+2]=char(region);
        return store(config(),d);
    }
    bool setCoins(int n) {
        string d;
        if(n<0 || n>coinLimit || !load(coinFile(),20,d) || le(d,0,4)!=0x4F00)return false;
        d[4]=char(n&255);d[5]=char(n>>8);
        bool ok=store(coinFile(),d);
        read();
        return ok;
    }
};
}
