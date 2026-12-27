#pragma once
#include <cmath>
#include <deque>
namespace banana { rnds::Bitmap read3dsIcon(const std::string& path); }

static rnds::Bitmap pngFile(const fs::path& file) {
    png_image p{};
    p.version=PNG_IMAGE_VERSION;
    rnds::Bitmap b;
    if (png_image_begin_read_from_file(&p,file.c_str()) && p.width && p.height &&
        p.width<=2048 && p.height<=2048) {
        p.format=PNG_FORMAT_RGBA;
        b.w=int(p.width); b.h=int(p.height);
        b.px.resize(PNG_IMAGE_SIZE(p));
        if (!png_image_finish_read(&p,nullptr,b.px.data(),0,nullptr)) b={};
    }
    png_image_free(&p);
    return b;
}

static uint32_t mixRGB(uint32_t a,uint32_t b,float t) {
    t=std::clamp(t,0.f,1.f);
    uint32_t result=0;
    for (int shift:{0,8,16})
        result|=uint32_t(((a>>shift)&255)*(1-t)+((b>>shift)&255)*t+.5f)<<shift;
    return result;
}

// Original 64-pixel landscapes for homebrew and dumps without readable SMDH.
// Their colours, skyline and emblem stay stable as the library is reordered.
static rnds::Bitmap landscape(uint64_t seed) {
    static constexpr uint32_t colors[][5]={
        {0x3e226b,0xee6086,0xffca76,0x9b3972,0x321d50},
        {0x072152,0x166ed9,0x77ebfc,0x2358b1,0x0d244f},
        {0x056675,0x32c987,0xe3f784,0x2a9575,0x0e4644},
        {0x59239e,0xa56be9,0xfcd2fb,0x7950c1,0x352565},
        {0xa62e43,0xfc6938,0xffdc67,0xc44b2c,0x652032},
        {0x135768,0x34bdc3,0xd4fcdf,0x267a94,0x16324f},
        {0x222260,0x5951d2,0xf382bb,0x443e92,0x1e1a4a},
        {0x832451,0xf35485,0xffb38b,0xb9406a,0x611a4d}
    };
    // 16-bit rows, drawn at 2x with a one-pixel rim and drop shadow.
    static constexpr uint16_t sprites[][16]={
        {0,0x0180,0x03c0,0x03c0,0x07e0,0x7ffe,0xffFF,0x7ffe,0x3ffc,0x1ff8,0x1ff8,0x3ffc,0x3e7c,0x383c,0x300c,0},
        {0,0x003e,0x00fe,0x01fe,0x03ce,0x07ce,0x1ffc,0x3ffc,0x7ff8,0x1ff0,0x0fe0,0x26e0,0x40c0,0x1900,0x2000,0},
        {0,0x1800,0x1c00,0x1e0c,0x1f3c,0x0ffc,0x07f8,0x03f0,0x0180,0x0180,0x0180,0x07e0,0x1ff8,0x3ffc,0x7ffe,0},
        {0,0,0x1ff8,0x3ffc,0x7ffe,0xffff,0xffff,0x7ffe,0x3ffc,0x1ff8,0x0ff0,0x07e0,0x03c0,0x0180,0,0},
        {0,0x0180,0x01c0,0x03c0,0x03e0,0x07e4,0x0ff4,0x2ffc,0x3ffc,0x3ffc,0x3e7c,0x3c3c,0x1818,0x1818,0x07e0,0},
        {0,0,0x0380,0x07c0,0x0fe0,0x1ff0,0x3ff8,0x7ffc,0xfffe,0xffff,0x7ffe,0x3ffc,0x381c,0x300c,0,0},
        {0,0,0x1c00,0x3e00,0x3f00,0x7ff0,0x7ff8,0x7ffc,0x7ffc,0x7ffe,0x7ffe,0x3ffc,0x1ff8,0x0ff0,0,0},
        {0,0,0x381c,0x7c3e,0xfe7f,0xffff,0xffff,0xffff,0x7ffe,0x3ffc,0x1ff8,0x0ff0,0x07e0,0x03c0,0x0180,0}
    };
    int kind=seed%8;
    auto& c=colors[kind];
    rnds::Bitmap b;
    b.w=b.h=64;
    b.px.resize(64*64*4);
    auto dot=[&](int x,int y,uint32_t v) {
        if(x<0 || x>=64 || y<0 || y>=64) return;
        auto* p=b.px.data()+4*(y*64+x);
        p[0]=v>>16; p[1]=v>>8; p[2]=v; p[3]=255;
    };
    for (int x=0;x<64;x++) {
        int high=40+int(5*sin((x+kind)*.18)+3*cos(x*.42+kind));
        int low=51+int(4*cos(x*.13+kind)+2*sin(x*.56));
        for (int y=0;y<64;y++) {
            uint32_t v=y<23?mixRGB(c[0],c[1],y/23.f):mixRGB(c[1],c[2],(y-23)/22.f);
            if (y>=high) v=c[3];
            if (y>=low) v=c[4];
            if (y>54 && (x*71+y*317+kind)%103<6) v=c[3];
            dot(x,y,v);
        }
    }
    for (int i=0;i<27;i++) {
        seed=seed*6364136223846793005ULL+1;
        int x=(seed>>32)%60+2,y=(seed>>44)%34+2;
        dot(x,y,0xfff9c6);
        if(i%6==0) for(int d:{-1,1}) {dot(x+d,y,0xfff9c6);dot(x,y+d,0xfff9c6);}
    }
    for(int pass=0;pass<2;pass++) for(int y=0;y<32;y++) for(int x=0;x<32;x++) {
        if (!(sprites[kind][y/2] & (1<<(15-x/2)))) continue;
        if (!pass) {
            for(int j=-2;j<=4;j++) for(int i=-2;i<=2;i++) dot(x+16+i,y+13+j,c[4]);
        } else {
            auto v=y>21 ? c[2] : x+y<20 ? 0xffffff : 0xfff6dc;
            if(kind==3 && (y==12 || abs(16-x)==(31-y)/3)) v=0xb6a3ff;
            if((kind==0 || kind==5) && (x/2==6 || x/2==9) && y>=13 && y<19) v=c[4];
            if(kind==1 && y>23 && x<12) v=0xffba41;
            dot(x+16,y+13,v);
        }
    }
    return b;
}

struct Artwork {
    struct Entry { int id; rnds::Bitmap icon; };
    std::deque<Entry> cache;
    const rnds::Bitmap& get(int id,const Item& item,const string& key) {
        for(auto& entry:cache) if(entry.id==id) return entry.icon;
        if(cache.size()>=24) cache.pop_front();
        auto icon=banana::read3dsIcon(item.file);
        if(icon.empty()) {
            auto file=item.file;
            file.replace_extension(".png");
            auto manual=pngFile(file);
            if(!manual.empty()) icon=rnds::cover(manual,160,160);
        }
        if(icon.empty()) icon=landscape(strtoull(key.c_str(),nullptr,10));
        cache.push_back({id,std::move(icon)});
        return cache.back().icon;
    }
};
