// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cassert>
#include <fstream>
#include <vector>
#include "shared-font.h"
namespace font_test {
using Bytes = std::vector<uint8_t>;
inline void word(Bytes& b, size_t at, uint32_t value) {
    for(int i=0;i<4;++i)b.at(at+i)=uint8_t(value>>(8*i));
}
// A synthetic one-glyph container. No font data from a console is needed.
inline Bytes fixture(uint32_t base=0) {
    Bytes b(0x80+20+32+32+32+20+24);
    word(b,0,2); word(b,4,1); word(b,8,b.size()-128);
    auto block=[&](int pos,const char* id,int size){
        std::memcpy(b.data()+128+pos,id,4); word(b,128+pos+4,size);
    };
    block(0,"CFNT",0x14feff);word(b,136,0x03000000);
    word(b,140,b.size()-128);word(b,144,4);
    block(20,"FINF",32);
    word(b,164,base+60);word(b,168,base+124);word(b,172,base+144);
    block(52,"TGLP",64);
    word(b,192,32); word(b,196,1); word(b,200,0x10001);
    word(b,204,0x80008); word(b,208,base+84);
    block(116,"CWDH",20); block(136,"CMAP",24);
    return b;
}
inline void write(const std::string& file,const Bytes& b) {
    std::ofstream out(file,std::ios::binary);
    out.write(reinterpret_cast<const char*>(b.data()),b.size());
    assert(out.good());
}
inline void validate() {
    auto b=fixture();
    assert(peel_font::valid(b.data(),b.size()));
    for(size_t i=0;i<b.size();++i)assert(!peel_font::valid(b.data(),i));
    for(auto pos:{0,4,8,128,132,140,144,148,152,164,168,172,180,184,192,208,244,248,256,264,268,276,280}){
        auto bad=b;word(bad,pos,0xffffffff);
        assert(!peel_font::valid(bad.data(),bad.size()));
    }
    b[131]='U'; b.resize(peel_font::limit);
    assert(peel_font::valid(b.data(),b.size()));
    b.push_back(0);assert(!peel_font::valid(b.data(),b.size()));
    for(auto name:{"../bad.bin","fonts/../bad.bin","fonts/f/b.bin","fonts/abc.ttf","fonts/abc\n.bin","/tmp/f.bin"})
        assert(!peel_font::validName(name));
}
} // namespace font_test
