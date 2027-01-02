// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. A small invented landscape shows what the picture
// settings do. It is computed here, so the package carries no image for it.
struct Rgb {
    float r=0,g=0,b=0;
    static Rgb hex(uint32_t c) { return {float(c>>16&255),float(c>>8&255),float(c&255)}; }
    Rgb operator*(float k) const { return {r*k,g*k,b*k}; }
    Rgb operator+(Rgb o) const { return {r+o.r,g+o.g,b+o.b}; }
    uint32_t packed() const {
        auto byte=[](float v){return uint32_t(std::clamp(v,0.f,255.f)+.5f);};
        return byte(r)<<16 | byte(g)<<8 | byte(b);
    }
};
// Calls color(u,v,i,j) for each panel pixel, with u and v from 0 to 1 and i and j
// in design units. Game colors do not follow the menu theme, so neither do these.
template<class F> void paint(int x,int y,int a,int b,F color) {
    const int line=stride(0), left=origin(0)+px(x), top=rise+px(y), n=px(a), m=px(b);
    for(int j=std::max(0,-top);j<m && top+j<topH;++j)
        for(int i=std::max(0,-left);i<n && left+i<line;++i)
            panels[0][size_t(top+j)*line+left+i]=color((i+.5f)/n,(j+.5f)/m,int(i/scale),int(j/scale)).packed();
}
// The upper screen of a 3DS covers x 0..5 and y 0..3. More is there to see above and below.
static Rgb landscape(float x,float y) {
    auto disc=[&](float cx,float cy,float rx,float ry){
        float a=(x-cx)/rx,b=(y-cy)/ry;return a*a+b*b<1;
    };
    Rgb c=y<2.1f?Rgb::hex(0x3f8fdc)*(1-std::clamp(y/2.1f,0.f,1.f))+Rgb::hex(0xbfe6f7)*std::clamp(y/2.1f,0.f,1.f):Rgb{};
    if(disc(4.15f,.62f,.34f,.34f))c=Rgb::hex(0xffdf70);
    if(disc(1.05f,.62f,.42f,.15f) || disc(1.35f,.52f,.3f,.19f) || disc(3.05f,-.17f,.5f,.12f) || disc(2.75f,-.2f,.3f,.14f))
        c=Rgb::hex(0xf7fbff);
    if(disc(1.1f,2.5f,1.9f,1.05f) || disc(4.3f,2.5f,1.6f,.8f))c=Rgb::hex(0x3f8f78);
    if(y>2.1f)c=Rgb::hex(0x74bd55);
    if(std::abs(x-2.05f-(y-2.3f)*.55f)<.12f+(y-2.3f)*.22f && y>2.3f)c=Rgb::hex(0xe6c98b);
    // A house and a tree.
    if(x>1.5f && x<2.6f && y>1.4f && y<2.35f)c=Rgb::hex(0xf3e2c4);
    if(x>1.92f && x<2.2f && y>1.82f && y<2.35f)c=Rgb::hex(0x8a5435);
    if(y>.85f && y<1.45f && std::abs(x-2.05f)<(y-.85f)*1.2f)c=Rgb::hex(0xd9483b);
    if(x>3.5f && x<3.68f && y>1.7f && y<2.4f)c=Rgb::hex(0x8a5435);
    if(disc(3.59f,1.4f,.48f,.5f))c=Rgb::hex(0x2f8a4b);
    for(float fx:{.5f,1.2f,3.5f,4.4f})
        if(disc(fx,3.2f,.1f,.1f))c=Rgb::hex(0xff7aa8);
    return c;
}
// The same steps as the real filter, with a wider cell and more contrast
// so the pattern can be seen in a picture this small.
static Rgb lcd(Rgb c,int mode,float strength,int i,int j) {
    if(mode<=0)return c;
    const int cx=i/2%2, cy=j/2%2, stripe=i/2%3;
    float r=1,g=1,b=1;
    if(mode==1)r=g=b=1.04f-.2f*cy;
    else if(mode==2)r=g=b=1.14f-.32f*cx-.4f*cy;
    else {
        const float row=1-.2f*cy;
        r=(.79f+.45f*(stripe==0))*row;g=(.79f+.45f*(stripe==1))*row;b=(.79f+.45f*(stripe==2))*row;
    }
    auto mix=[&](float k){return 1+(k-1)*strength;};
    return {c.r*mix(r),c.g*mix(g),c.b*mix(b)};
}
static Rgb warmed(Rgb c) {
    const float luma=.2126f*c.r+.7152f*c.g+.0722f*c.b;
    c=Rgb{luma,luma,luma}*.2f+c*.8f;
    return {c.r,c.g*.96f,c.b*.88f};
}
// Left of the line is the picture as it was, right of it with the setting.
template<class F> void splitPicture(bool on,F change) {
    constexpr int x=417,y=109,a=165,b=99;
    paint(x,y,a,b,[&](float u,float v,int i,int j){
        auto c=landscape(u*5,v*3);
        return on && i>=a/2?change(c,i,j):c;
    });
    if(on)box(0,x+a/2-1,y-5,2,b+10,1,gold);
}
// Centers what is seen of a text, not its line box, so each script sits in the
// middle of a bubble or a key. Nothing here is a key hint to leave out.
void inkText(const string& text,int x,int y,int a,int b,int size,uint32_t color) {
    auto line=fitLine(text,size,a);
    rnds::TextStyle style{font,float(px(size))};
    const auto& ink=rnds::renderLine(line,style,1,font->ascent(style.size)).bmp;
    int x0=ink.w,x1=0,y0=ink.h,y1=0;
    for(int j=0;j<ink.h;++j)for(int i=0;i<ink.w;++i)if(ink.px[j*ink.w+i]>=64) {
        x0=std::min(x0,i);x1=std::max(x1,i+1);y0=std::min(y0,j);y1=std::max(y1,j+1);
    }
    if(x0<x1)draw(0,ink,px(x)+(px(a)-x0-x1)/2,px(y)+(px(b)-y0-y1)/2,color);
}
void route(const char* from,const char* to,bool second) {
    constexpr uint32_t dim=0x555767;
    auto pill=[&](const char* text,int y,bool lit){
        box(0,444,y,111,31,8,lit?gold:dim);
        box(0,446,y+2,107,27,6,ink);
        inkText(text,448,y,103,31,17,lit?gold:muted);
    };
    for(int y:{137,176})box(0,499,y,2,11,1,dim);
    if(second)pill(from,105,false);
    else mark(0,484,103,33,MARK_CUBE,muted);
    pill(to,second?144:143,true);
    mark(0,484,186,33,MARK_CHIP,muted);
}
bool pictureDiagram(int row,int mode) {
    constexpr uint32_t dim=0x555767, accent=0x79dfc2;
    if(row==DISPLAY_API)route("",mode?"Vulkan":"OpenGL",false);
    else if(row==DISPLAY_VK_DRIVER)route("Vulkan",mode?"MaliSX2":"Arm",true);
    else if(row==FILTER_MODE)splitPicture(mode,[&](Rgb c,int i,int j){return lcd(c,mode,1,i,j);});
    else if(row==FILTER_STRENGTH)splitPicture(true,[&](Rgb c,int i,int j){return lcd(c,2,(mode+1)/4.f,i,j);});
    else if(row==FILTER_COLOR)splitPicture(mode,[&](Rgb c,int,int){return warmed(c);});
    else if(row==FILTER_SCREEN) {
        for(int s=0;s<2;++s) {
            const bool lit=!mode || mode==s+1;
            const int a=s?76:95,x=500-a/2,y=s?167:101;
            box(0,x-3,y-3,a+6,60,4,lit?gold:dim);
            paint(x,y,a,54,[&](float u,float v,int i,int j){
                auto c=s?landscape(1+u*3,.9f+v*1.8f):landscape(u*5,v*3);
                return lit?lcd(c,2,1,i,j):c;
            });
        }
    } else if(row==DISPLAY_VERT) {
        // The same scale throughout: a 4:3 picture shows more, it does not stretch.
        auto screen=[&](int x,int y,int a,bool tall){
            paint(x,y,a,a*3/4,[&](float u,float v,int,int){
                const float at=v*3.75f-.375f;
                return tall || (at>=0 && at<3)?landscape(u*5,at):Rgb{};
            });
        };
        if(mode==1) {
            screen(416,117,81,true);screen(503,117,81,false);
            inkText("3D",416,180,81,32,18,gold);inkText("2D",503,180,81,32,18,muted);
        } else {
            screen(425,103,150,mode==2);
            if(mode)for(int y:{114,203})for(int i=0;i<13;++i)box(0,425+i*12,y,6,2,1,gold);
        }
    } else if(row==DISPLAY_SCALING) {
        constexpr int cols=22,rows=15;
        paint(417,104,165,112,[&](float u,float v,int,int){
            auto cell=[&](int i,int j){return landscape(1.1f+(std::clamp(i,0,cols-1)+.5f)/cols*3,.75f+(std::clamp(j,0,rows-1)+.5f)/rows*2);};
            float x=u*cols,y=v*rows;
            if(mode)return cell(int(x),int(y));
            x-=.5f;y-=.5f;
            const int i=int(std::floor(x)),j=int(std::floor(y));
            const float a=x-i,b=y-j;
            return (cell(i,j)*(1-a)+cell(i+1,j)*a)*(1-b)+(cell(i,j+1)*(1-a)+cell(i+1,j+1)*a)*b;
        });
    } else if(row==DISPLAY_LOOKAHEAD) {
        // Above, the frames. Below, the preparation, which starts sooner when on.
        for(int i=0;i<6;++i) {
            const bool late=!mode && (i==3 || i==4);
            box(0,424+i*26,113,21,40,5,late?dim:gold);
            if(!late)mark(0,427+i*26,125,15,MARK_CUBE,ink);
        }
        mark(0,mode?424:476,172,28,MARK_CHIP,accent);
        box(0,mode?457:509,183,45,7,3,accent);
        box(0,502+(mode?0:52),158,2,32,1,accent);
    } else if(row==DISPLAY_LATENCY) {
        const int n=mode?2:5;
        mark(0,420,143,32,MARK_CHIP,muted);
        for(int i=0;i<5;++i)box(0,462+i*15,i<n?139:155,10,i<n?40:8,3,i<n?gold:dim);
        mark(0,547,143,32,MARK_AUDIO,accent);
    } else if(row==DISPLAY_SLIDER) {
        inkText(mode?"1%":"0%",420,106,160,58,38,mode?gold:muted);
        box(0,431,184,138,8,4,dim);
        if(mode)box(0,431,184,16,8,4,gold);
        box(0,mode?436:424,174,16,28,6,mode?gold:paper);
    } else if(row==DISPLAY_TIMING) {
        constexpr int busy[]={62,96,44};
        for(int i=0;i<3;++i) {
            const int y=111+i*34;
            if(mode)box(0,430,y,138,24,6,0x2f5a50);
            box(0,430,y,busy[i],24,6,gold);
            if(mode)box(0,565,y-4,3,32,1,accent);
            else box(0,430+busy[i],y-4,3,32,1,accent);
        }
#ifdef PEEL_IDLE_HEADER
    } else if(row==DISPLAY_IDLE) {
        for(int s=0;s<2;++s) {
            const int a=s?76:95,x=500-a/2,y=s?167:101;
            paint(x,y,a,54,[&](float u,float v,int,int){
                return (s?landscape(1+u*3,.9f+v*1.8f):landscape(u*5,v*3))*(s && mode?.25f:1);
            });
        }
        if(mode)mark(0,487,181,27,MARK_TIME,gold);
#endif
    } else return false;
    return true;
}
