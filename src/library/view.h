#pragma once
#include "include/peel_paths.h"
#include <chrono>
#include "play-card/card.h"
#include "play-card/marks.h"
#include "play-card/setting-guide.h"
#include "touch-text.h"
#ifndef PEEL_LICENSES
#define PEEL_LICENSES PEEL_APP_ROOT "/runtime/licenses/"
#endif
constexpr uint32_t gold = 0xffa334, paper = 0xf9f5ec, muted = 0xb5b4bd, ink = 0x121215;

struct View {
    bool light=false, animations=true;
    // Map only UI masks and fills. Full-color icons, QR modules and game images bypass the palette.
    uint32_t ui(uint32_t color) const {
        if (!light) return color;
        switch (color) {
        case ink: return 0xf7f4ee;
        case paper: return 0x252321;
        case muted: return 0x56565e;
        case gold: return 0xa44108;
        case 0xffc44d: return 0xb95700;
        case 0x82838d: return 0x74747a;
        case 0xff7166: case 0xff7268: case 0xff8270: return 0xab2921;
        case 0x79dfc2: case 0x82e2be: return 0x00654f;
        case 0x163831: case 0x163e35: return 0xd1efe4;
        case 0xe6e7ea: return 0x413b37;
        case 0x291c12: case 0x34291f: case 0x392b1d: case 0x3c2c21:
        case 0x473020: case 0x483222: case 0x49331e: case 0x493322:
        case 0x503420: case 0x523522: return 0xffdfbd;
        case 0x18191f: case 0x191a20: case 0x202126: case 0x202128:
        case 0x222328: case 0x22232b: case 0x24252d: case 0x25262e: return 0xffffff;
        case 0x272831: case 0x292a33: case 0x292b33: case 0x303038:
        case 0x30313a: case 0x313138: case 0x393a44: case 0x393b44: return 0xe8e4df;
        case 0x40424c: case 0x41434d: case 0x42434b: case 0x42444e:
        case 0x45444a: case 0x474852: case 0x494b55: case 0x555767: case 0x585966: return 0xcfc9c0;
        default: return color;
        }
    }
    int w, h;
    // The upper panel may be wider than the lower one. Layouts keep their
    // 640-unit coordinates, centered on it, and may use the space beside them.
    int topW, topH;
    // Pages of 480 units are in the middle of a higher upper panel. The shelf uses all of it.
    int rise=0;
    // No buttons at hand, only touch: leave out the key caps and key names.
    bool touch=false;
    float scale;
    std::shared_ptr<rnds::Font> font;
    rnds::Bitmap logo;
    vector<uint32_t> panels[2];
    int px(int value) const { return int(value * scale + .5f); }
    int stride(int screen) const { return screen ? w : topW; }
    int nudge=0;
    int origin(int screen) const { return screen ? 0 : (topW-w)/2+px(nudge); }
    // Units available on each side of the 640-unit area. Zero on equal panels.
    int side() const { return int((topW-w)/2/scale); }
    // A wide window of its own has the app's button in this corner.
    bool cornerUsed() const {
#ifdef PEEL_TOP_SIZE
        return side()>=90;
#else
        return false;
#endif
    }
    int gridColumns() const { return tall() ? 3 : side()>=90 ? 6 : 4; }
    // Move one upper-screen group as a unit, toward either edge.
    struct Nudge {
        View& v;
        Nudge(View& view,int by):v(view) { v.nudge=by; }
        ~Nudge() { v.nudge=0; }
    };
    // Text and icons at the left or right margin keep that margin on a wide panel.
    int edge(int screen,int x,int width,int align) const {
        if(screen || nudge || x<20) return 0;
        if(!align) return x<=95 ? -side() : 0;
        return align==2 && x+width>=580 && x+width<=640 ? side() : 0;
    }

    void setLanguage(peel::Language next) {
        lang=next;
        font=rnds::Font::load(lang==peel::KO ? "NotoSansKR-600.ttf" : "/usr/share/banana/banana/fonts/Inter-SemiBold.ttf");
        if (!font) font=rnds::Font::load("/usr/share/banana/banana/fonts/Inter-SemiBold.ttf");
#ifdef PEEL_BUNDLED_FONT_FALLBACK
        if (!font) font=rnds::Font::load("NotoSansKR-600.ttf");
#endif
        if (!font) throw std::runtime_error("Inter font unavailable");
    }

    View(int width, int height, peel::Language lang, int topWidth=0) : w(width), h(height),
        topW(std::max(width,topWidth)), topH(height), scale(width / 640.f),
        logo(pngFile("logo.png")) {
        setLanguage(lang);
        if (logo.empty()) logo=pngFile("icon.png");
        const int most=w>1024 ? px(112) : 160; // the start page draws it 112 wide
        if (logo.w>most) logo=rnds::resize(logo,most,most);
        // TextStyle sizes are already in panel pixels (px), and renderLine uses scale 1.
        // Applying the panel scale again would measure a different CJK pixel size.
        rnds::setFallbackFont(rnds::Font::load(
            "/usr/share/banana/rnds/fonts/fusion-pixel-12px-proportional-zh_hans.ttf"), width==640?1:12, 1.0f);
        for (int s=0;s<2;++s) panels[s].resize(size_t(stride(s)) * h);
    }

    // Another size for the upper panel. False when it has that already.
    bool fit(int width,int height,bool onlyTouch) {
        width=std::max(w,width);height=std::max(h,height);
        if(width==topW && height==topH && touch==onlyTouch) return false;
        topW=width;topH=height;touch=onlyTouch;
        panels[0].assign(size_t(topW)*topH,ui(ink));
        pull=Pull{};
        for(auto& s:strips) s=Strip{};
        return true;
    }
    // Letters that are data here, as the names of two tests, and not keys.
    struct Literal {
        View& v; bool before;
        explicit Literal(View& view):v(view),before(view.literal) {v.literal=true;}
        ~Literal() {v.literal=before;}
    };
    bool literal=false;
    peel::Language lang{};
    string bare(const string& text) const {return touch && !literal?peel::withoutKeys(text,lang):text;}
    void draw(int screen, const rnds::Bitmap& b, int x, int y, uint32_t tint = 0, banana::Damage clip={}) {
        if (b.alpha) tint=ui(tint);
        const int line=stride(screen), left=origin(screen), top=screen?0:rise;
        if(clip.empty()) clip={-left,-top,line-left,(screen?h:topH)-top};
        for (int j=std::max(0,clip.y0-y); j<std::min(b.h,clip.y1-y); ++j) {
            for (int i=std::max(0,clip.x0-x); i<std::min(b.w,clip.x1-x); ++i) {
                auto& dst = panels[screen][(top+y+j)*line + left+x+i];
                auto p = &b.px[(j*b.w+i) * (b.alpha ? 1 : 4)];
                uint32_t alpha = b.alpha ? p[0] : p[3];
                uint32_t src = b.alpha ? tint : (p[0]<<16 | p[1]<<8 | p[2]);
                if (alpha == 255) dst = src;
                else if (alpha) {
                    uint32_t out = 0;
                    for (int shift : {0, 8, 16})
                        out |= ((((src>>shift)&255)*alpha + ((dst>>shift)&255)*(255-alpha))/255) << shift;
                    dst = out;
                }
            }
        }
    }

    // Keep short UI labels at their design size. Narrow labels can step down
    // two units before the renderer uses an ellipsis.
    rnds::TextLine fitLine(const string& value,int& size,int width,bool ellipsis=true) const {
        auto chars=rnds::utf8to32(value);
        int minimum=std::max(int(PEEL_HINT),size-2);
        for(;size>minimum;--size){
            auto line=rnds::layoutLine(chars,{font,float(px(size))});
            if(line.width<=px(width))return line;
        }
        if(!ellipsis)return rnds::layoutLine(chars,{font,float(px(size))});
        return rnds::layoutEllipsis(chars,{font,float(px(size))},px(width));
    }
    // Title blocks have a fixed center and never push the controls below them.
    int titleBlock(const string& value,int center,int width,int size,int screen=0) {
        int use=size;
        if(fitLine(value,use,width,false).width<=px(width)) {
            textAt(screen,value,(640-width)/2,center-(use+6)/2,use,paper,width,1);
            return 1;
        }
        use=std::min(int(PEEL_ACTION),use);
        rnds::TextStyle style{font,float(px(use))};
        char lines[2][HELP_BYTES]{};
        int n=help_wrap(value.c_str(),px(width),lines,2,[](const char* s,void* p){
            auto& st=*static_cast<rnds::TextStyle*>(p);
            return int(std::ceil(rnds::layoutLine(rnds::utf8to32(s),st).width));
        },&style);
        for(int i=0;i<n;++i)textAt(screen,lines[i],(640-width)/2,center-((use+8)*n)/2+i*(use+8),use,paper,width,1);
        return n;
    }
    // Center the visible ink, including fallback glyphs and fitted labels.
    // Font ascent alone includes different amounts of whitespace per script.
    // Keys and list rows share one baseline: the middle of a capital is the middle of
    // the box, so q and g hang below it instead of riding up. Other scripts keep their own shape.
    void lineText(int screen,const string& said,int x,int top,int height,int size,uint32_t color,int width,int align=0) {
        string level;
        for(size_t i=0;i<said.size();++i) {
            unsigned char c=said[i];
            if(c<0x80)level+=c==' '?' ':'H';
            else if(c<0xD4){level+='H';++i;}
            else {level=said;break;}
        }
        rowText(screen,said,x,top,height,size,color,width,align,level);
    }
    void rowText(int screen,const string& said,int x,int top,int height,int size,uint32_t color,int width,int align=0,const string& level="") {
        const string str=bare(said);
        x+=edge(screen,x,width,align);
        auto line=fitLine(str,size,width);
        rnds::TextStyle style{font,float(px(size))};
        auto text=rnds::renderLine(line,style,1,font->ascent(style.size));
        const auto shape=level.empty()?text:rnds::renderLine(rnds::layoutLine(rnds::utf8to32(level),style),style,1,font->ascent(style.size));
        const auto& b=shape.bmp;
        auto blank=[&](int y) {
            auto start=b.px.begin()+y*b.w;
            return std::none_of(start,start+b.w,[](unsigned char a){return a>=16;});
        };
        int first=0,end=b.h;
        while(first<end && blank(first))++first;
        if(first==end)return;
        while(blank(end-1))--end;
        int left=px(x)+int((px(width)-line.width)*align/2);
        draw(screen,text.bmp,left-text.padX,px(top)+(px(height)-(end-first))/2-first+shape.padY-text.padY,color);
    }
    void label(int screen, const string& said, int x, int y, int size, uint32_t color, int width, bool center=false) {
        const string str=bare(said);
        int fit=size;
        auto line=fitLine(str,fit,width);
        y+=(size-fit)/2;
        rnds::TextStyle style{font, float(px(fit))};
        auto text = rnds::renderLine(line, style, 1, font->ascent(style.size));
        int left = center ? int((w-line.width)/2) : px(x);
        draw(screen, text.bmp, left-text.padX, px(y)-text.padY, color);
    }

    // Only the two strips of text need repainting while a long title scrolls.
    struct Strip {
        rnds::TextBitmap text;
        banana::Damage area;
        int overflow=0, offset=0, baseline=0;
        uint32_t color=0, bg=0;
    } strips[2];
    static int64_t ticks() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
    int64_t selectedAt=0, nextTick=0;
    // poll() uses -1 for an indefinite wait, including while editing settings.
    int animationTimeout(int idle, int64_t now) const {
        if (!nextTick) return idle;
        const int delay = int(std::max<int64_t>(0, nextTick-now));
        return idle < 0 ? delay : std::min(idle, delay);
    }
    int selection=-1;
    void resetTitles(int id,bool settingsOpen=false) {
        if(!settingsOpen)tabSlide={};
        for(auto& s:strips) s=Strip{};
        if(selection!=id) selectedAt=ticks();
        selection=id; nextTick=0;
    }
    void title(int screen,const string& name,int x,int y,int size,int width,uint32_t color,uint32_t bg) {
        rnds::TextStyle style{font,float(px(size))};
        auto line=rnds::layoutLine(rnds::utf8to32(name),style);
        if (!animations || line.width<=px(width)) {
            textAt(screen,name,x,y,size,color,width,screen==0);
            return;
        }
        auto& s=strips[screen];
        s.text=rnds::renderLine(line,style,1,font->ascent(style.size));
        s.area={px(x),px(y-2),px(x)+px(width),px(y+size+7)};
        s.overflow=std::max(1,int(std::ceil(line.width))-px(width));
        s.baseline=px(y);
        s.color=color; s.bg=bg; s.offset=-1;
    }
    PeelMotion motion{};
    void mark(int screen,int x,int y,int size,int kind,uint32_t color) {
        if(x<=60) x+=edge(screen,x,size,0);
        const int line=stride(screen), left=origin(screen)+px(x);
        const int top=(screen?0:rise)+px(y);
        if (left<0 || px(y)<0 || left+px(size)>line || top+px(size)>(screen?h:topH)) return;
        peel_mark(panels[screen].data()+top*line+left,line,px(size),kind,ui(color));
    }
    void labMotion(int64_t now,banana::Damage* dirty=nullptr) {
        if (!motion.initialized) return;
        auto cursor=[&](int a,int b,int offset,int width,int height,bool vertical) {
            if (dirty && a==b) return;
            int pos=peel_position(a,b,now-motion.start);
            int lo=std::min(a,b), hi=std::max(a,b);
            int x=vertical?offset:lo,y=vertical?lo:offset;
            int right=px(vertical?offset:hi)+px(width),bottom=px(vertical?hi:offset)+px(height);
            if (dirty) {
                for (int j=px(y);j<bottom;++j)
                    std::fill(panels[1].begin()+j*w+px(x),panels[1].begin()+j*w+right,ui(ink));
                dirty->add(banana::Damage{px(x),px(y),right,bottom});
            }
            box(1,vertical?offset:pos,vertical?pos:offset,width,height,2,gold);
        };
        if (motion.toX>0) cursor(motion.fromX,motion.toX,60,48,3,false);
        cursor(motion.fromY,motion.toY,9,4,23,true);
        if (peel_moving(&motion,now)) nextTick=now+17;
    }
    // Animate panel changes only. Highlight moves, held keys and touches always
    // use the final layout. The upper screen never moves under a reading user.
    int scene=-1, direction=0;
    int64_t sceneAt=0;
    vector<uint32_t> slidePixels;
    static int sceneFor(const Catalog& m) {
        if(m.mi.page)return 180+int(m.mi.page);
        if(m.updates.reading())return 160;
        if(m.updates.open)return 150;
        if(m.welcome)return 130+m.guidePage;
        if(m.credits)return 120;
        if(m.renaming)return 110;
        if(m.mapping.open)return 100+int(m.mapping.page);
        if(m.tools.open)return 90+m.tools.page;
        if(m.learning.open)return 86;
        if(m.mods.active)return 85;
        if(m.editing)return 70+m.settingsPage();
        if(m.session.page)return 50+int(m.session.page);
        if(m.resume>=0)return 45;
        if(m.lab.open)return 36+m.lab.page;
        if(m.cardOpen)return 30;
        if(m.searching)return 20;
        return m.tab;
    }
    void changeScene(int id,int64_t now) {
        direction=!animations || scene<0 || scene==id?0:id>scene?1:-1;
        scene=id;sceneAt=now;
    }
    const uint32_t* lowerFrame(int64_t now,banana::Damage& area) {
        if(!animations || !direction)return panels[1].data();
        area={0,0,w,h};
        int shift=peel_position(px(12),0,now-sceneAt);
        if(!shift){direction=0;return panels[1].data();}
        // Reuse one scratch panel in the library, never in a running game.
        if(slidePixels.empty()) {
            try {slidePixels.resize(size_t(w)*h);}
            catch(const std::bad_alloc&) {direction=0;return panels[1].data();}
        }
        for(int j=0;j<h;j++){
            const auto *src=panels[1].data()+j*w;
            auto *dst=slidePixels.data()+j*w;
            if(direction>0) {
                std::fill_n(dst,shift,src[0]);
                std::copy_n(src,w-shift,dst+shift);
            }else{
                std::copy_n(src+shift,w-shift,dst);
                std::fill_n(dst+w-shift,shift,src[w-1]);
            }
        }
        if(!nextTick || nextTick>now+17)nextTick=now+17;
        return slidePixels.data();
    }
    // shown: the panels are on screen already, where a page that moves has the title in its picture.
    void animate(int64_t now,banana::Damage damage[2],bool shown=false) {
        nextTick=0;
        labMotion(now,&damage[1]);
        paintTabSlide(now,&damage[1]);
        for(int i=0;i<2;++i) {
            auto& s=strips[i];
            if(s.overflow<=0 || (!i && shown && pull.on)) continue;
            double wake=-1;
            bool moving=false;
            int offset=int(rnds::marqueeOffset(now-selectedAt,s.overflow/scale,&moving,&wake)*scale+.5f);
            auto due=now+(moving?30:std::max(1,int(wake+.99)));
            if(!nextTick || due<nextTick) nextTick=due;
            if(s.offset==offset) continue;
            s.offset=offset;
            auto a=s.area;
            const int left=origin(i),top=i?0:rise;
            for(int y=top+a.y0;y<top+a.y1;++y)
                std::fill_n(panels[i].begin()+y*stride(i)+left+a.x0,a.x1-a.x0,ui(s.bg));
            draw(i,s.text.bmp,a.x0-offset-s.text.padX,s.baseline-s.text.padY,s.color,a);
            damage[i].add(banana::Damage{left+a.x0,top+a.y0,left+a.x1,top+a.y1});
        }
    }
    void showCredits(const Labels& words,const string& version) {
        auto tr=[&](peel::Text t){return t.get(words.lang);};
        for (auto& p:panels) std::fill(p.begin(),p.end(),ui(ink));
        for (auto& s:strips) s=Strip{};
        nextTick=0;
        motion={};
        tabSlide={};
        picture(0,logo,282,26,76,19);
        label(0,"Peel",0,113,33,paper,586,true);
        label(0,version,0,161,17,gold,570,true);
        box(0,22,206,596,225,19,0x24252d);
        label(0,tr({"Development","개발","开发","開發"}),0,227,17,muted,565,true);
        label(0,"Noctil Patchworks  ·  @ievy3",0,257,23,paper,565,true);
        label(0,tr({"Based on","기반 프로젝트","基于","基於"}),0,311,17,muted,565,true);
        label(0,"Azahar RF  ·  rfandango & contributors",0,340,19,paper,565,true);
        label(0,"Azahar   /   Citra   /   Mesa   /   BananaOS",0,377,17,muted,565,true);
        label(1,tr({"Credits & licenses","크레딧 및 라이선스","致谢与许可","致謝與授權"}),25,19,23,paper,590);
        box(1,22,72,596,196,16,0x24252d);
        label(1,"© 2026 Noctil Patchworks  ·  Peel",40,91,18,paper,555);
        label(1,"© 2014–2026 Citra and Azahar contributors",40,126,17,muted,555);
        label(1,tr({"Redistribution allowed under GNU GPL v3.","GNU GPL v3에 따라 재배포할 수 있습니다.","可按 GNU GPL v3 条款再分发。","可按 GNU GPL v3 條款再散布。"}),40,164,17,paper,555);
        label(1,tr({"No warranty. See included terms for each component.","보증 없이 제공됩니다. 구성 요소별 조건은 동봉된 파일을 참조하세요.","不提供担保。各组件条款见随附文件。","不提供擔保。各元件條款見隨附檔案。"}),40,200,16,muted,555);
        label(1,PEEL_LICENSES,40,233,16,gold,555);
        label(1,tr({"Source & full notices","소스 및 전체 고지","源码和完整声明","原始碼與完整聲明"}),26,296,17,muted,585);
        label(1,"github.com/ievy3/Peel-3DS",26,327,21,gold,580);
        label(1,"THIRD_PARTY.md   /   Releases",26,367,16,paper,580);
        cardButton(22,415,218,57,"B",tr({"Back","뒤로","返回","返回"}));
        cardButton(252,415,366,57,"X",tr({"Quick guide","빠른 안내","快速指南","快速指南"}),true);
    }

    #include "settings-detail.h"
    #include "hybrid-view.h"
    struct PainterTarget {View* view;bool preview;};
    map_painter menuPainter(PainterTarget& target) {
        return {&target,
            [](void* p,int s,int x,int y,int w,int h,int r,uint32_t c){
                auto t=static_cast<PainterTarget*>(p);
                if(!s || !t->preview)t->view->box(s,x,y,w,h,r,c);
            },
            [](void* p,int s,int x,int y,int size,int w,uint32_t c,const char* text,int a){
                auto t=static_cast<PainterTarget*>(p);
                if(!s || !t->preview)t->view->rowText(s,text,x,y-size,2*size,size,c,w,a);
            },w};
    }
    void drawButtons(const peel::ButtonEditor& editor,peel::Language lang,bool preview=false) {
        PainterTarget target{this,preview};
        editor.draw(menuPainter(target),lang);
    }
    void settings(const Labels& words, const Item& game, const peel::Preferences& prefs, bool empty,const Catalog *model=nullptr) {
        if (motion.toX>0) motion={};
        resetTitles(-1,true);
        using peel::Text;
        auto tr = [&](Text t) { return t.get(words.lang); };
        for (auto& p : panels) std::fill(p.begin(), p.end(), ui(ink));
        if(model && model->learning.open){learningView(words,*model);return;}
        if(model && model->mods.active){motion={};tabSlide={};profileList(words,*model);return;}
        if(model && model->hub){motion={};nextTick=0;hubView(words,*model);return;}
        if(model && model->mapping.open) {
            motion={};tabSlide={};nextTick=0;drawButtons(model->mapping,words.lang);return;
        }
        int action=model?model->settingAction:DISPLAY_NONE;
        bool playable=!empty && (!model || !model->package());
        auto actionIcon=[](int a){return a==DISPLAY_SCALE?MARK_AUTO:a==DISPLAY_ADVICE?MARK_ADVICE:MARK_SLIDERS;};
        auto openLabel=tr({"Open","열기","打开","開啟"});
        bool appSettings=prefs.section()==2;
        bool fontSettings=appSettings && prefs.local;
        int appRow=appSettings && model?model->appRow:0;
        auto appName=[&](int n){
            if(prefs.isMii(n))return "Mii";
            if(fontSettings)return peel::GameFonts::label.get(words.lang);
            if(n==peel::AppDiagnostics)return peel::diagnosticsLabel.get(words.lang);
            if(n==peel::AppAchievements)return peel::achievementsLabel.get(words.lang);
            if(n==peel::AppIndicator)return peel::indicatorLabel.get(words.lang);
            if(n==peel::AppScreenOff)return peel::screenOffLabel.get(words.lang);
            return (n==peel::AppAnimations?peel::animationsLabel:n==peel::AppVolume?peel::menuVolumeLabel:peel::sortLabel).get(words.lang);
        };
        auto appMark=[&](int n){return prefs.isMii(n)?MARK_LIBRARY:fontSettings?MARK_FONT:n==peel::AppDiagnostics?MARK_LOG:n==peel::AppAchievements?MARK_TROPHY:n==peel::AppIndicator?MARK_VOLUME:n==peel::AppScreenOff?MARK_AUTO:n==peel::AppAnimations?MARK_ANIMATIONS:n==peel::AppVolume?MARK_AUDIO:MARK_LIBRARY;};
        auto appValue=[&](int n)->string{
            if(prefs.isMii(n))return prefs.miiLabel(words.lang);
            if(fontSettings)return peel::GameFonts::title(prefs,words.lang);
            if(n==peel::AppDiagnostics)return (prefs.diagnostics()?peel::on:peel::off).title.get(words.lang);
            if(n==peel::AppAchievements)return (prefs.achievements()?peel::on:peel::off).title.get(words.lang);
            if(n==peel::AppIndicator)return (prefs.indicator()?peel::on:peel::off).title.get(words.lang);
            if(n==peel::AppScreenOff)return prefs.screenOffValue(words.lang);
            if(n==peel::AppAnimations)return (prefs.animations()?peel::on:peel::off).title.get(words.lang);
            return n==1?std::to_string(prefs.menuVolume())+"%":peel::sortModes[int(prefs.order())].get(words.lang);
        };
        bool buttons=model && model->mapFocus && prefs.section()==3;
        bool calibration=model && model->calFocus && prefs.section()==3;
        const auto& opt = peel::options[prefs.row];
        const bool shared=peel::sharedGraphics(prefs.row), mods=prefs.row==peel::modRow;
        const bool perGame=action?action!=DISPLAY_MORE:shared ? mods && !empty : prefs.local;
        const auto scope = perGame ? tr({"This game","이 게임","当前游戏","目前遊戲"})
                                       : tr({"All games","전체 게임","所有游戏","所有遊戲"});
        if(appRow && fontSettings && !prefs.isMii(appRow)){
            using F=peel::GameFonts;
            const auto& fonts=model->fonts;
            const bool rejected=!fonts.rejected.empty(),missing=!fonts.found(prefs);
            const bool legacy=F::selected(prefs)==peel_font::legacy && !rejected;
            infoCard(game.title,appGoal(ART_FONT,words.lang),appName(appRow),rejected?fonts.rejected:appValue(appRow),
                prefs.failed || rejected || missing?0xff8270:gold,
                string(tr({"3DS shared font files (.bin)","3DS 공유 글꼴 파일 (.bin)","3DS 共享字库文件 (.bin)","3DS 共用字型檔案 (.bin)"}))+"\n"+fonts.root.string()+(legacy?"/":"/fonts/"),
                [&]{appPicture(ART_FONT,!legacy);});
            infoFoot(prefs.failed?tr({"Save failed","저장 실패","保存失败","儲存失敗"}):
                rejected?F::retry.get(words.lang):missing?F::missing.get(words.lang):
                fonts.files.empty()?tr({"No fonts found. Add a file and reopen settings.","글꼴이 없습니다. 파일을 넣고 설정을 다시 여세요.",
                    "未找到字库，请添加文件并重新打开设置。","找不到字型，請新增檔案並重新開啟設定。"}):
                tr({"Left / Right   Choose   ·   X   Default","좌우   선택   ·   X   기본값","左右   选择   ·   X   默认","左右   選擇   ·   X   預設"}),
                F::cold.get(words.lang));
        }
        else if(appRow){
            bool audio=appRow==1;
            const int art=prefs.isMii(appRow)?ART_MII:appRow==peel::AppDiagnostics?ART_DIAGNOSTICS:appRow==peel::AppIndicator?ART_INDICATOR:
                appRow==peel::AppAchievements?ART_ACHIEVEMENTS:
                appRow==peel::AppScreenOff?ART_SCREEN_OFF:appRow==peel::AppAnimations?ART_ANIMATIONS:audio?ART_VOLUME:ART_ORDER;
            const int state=art==ART_DIAGNOSTICS?prefs.diagnostics():art==ART_INDICATOR?prefs.indicator():art==ART_SCREEN_OFF?prefs.screenOff():
                art==ART_ACHIEVEMENTS?prefs.achievements():
                art==ART_ANIMATIONS?prefs.animations():audio?prefs.menuVolume():int(prefs.order());
            auto help=prefs.isMii(appRow)?tr({"Left/right to select. A opens Mii settings.","좌우로 선택하고 A로 Mii 설정을 여세요.","左右选择，按 A 打开 Mii 设置。","左右選擇，按 A 開啟 Mii 設定。" }):
                appRow==peel::AppDiagnostics?peel::diagnosticsHelp.get(words.lang):
                appRow==peel::AppAchievements?peel::achievementsHelp.get(words.lang):
                appRow==peel::AppIndicator?peel::indicatorHelp.get(words.lang):
                appRow==peel::AppScreenOff?peel::screenOffHelp.get(words.lang):
                appRow==peel::AppAnimations?peel::animationsHelp.get(words.lang):audio?peel::menuVolumeHelp.get(words.lang):
                tr({"Sort All and Favorites. Recent keeps its order.","전체와 즐겨찾기 탭에 적용됩니다. 최근 실행 순서는 유지됩니다.","仅更改全部和收藏的顺序。","僅變更全部和收藏的順序。"});
            infoCard(scope,appGoal(art,words.lang),appName(appRow),appValue(appRow),prefs.failed?0xff8270:gold,help,[&]{appPicture(art,state);});
            label(0,prefs.failed?tr({"Save failed","저장 실패","保存失败","儲存失敗"}):
                audio && peel::lab::field(prefs.system,"sounds")=="off"?
                tr({"Sounds are off in BananaOS","BananaOS 효과음이 꺼져 있습니다","BananaOS 音效已关闭","BananaOS 音效已關閉"}):
                (prefs.isMii(appRow) || appRow==peel::AppIndicator || appRow==peel::AppScreenOff || appRow==peel::AppAchievements || appRow==peel::AppDiagnostics)?tr({"Next game launch","다음 게임 실행부터 적용","下次启动游戏时生效","下次啟動遊戲時生效"}):
                tr({"Applies immediately","즉시 적용됩니다","立即生效","立即生效"}),0,402,18,prefs.failed?0xff7268:muted,598,true);
        }
        else if(action) {
            bool more=action==DISPLAY_MORE;
            const int art=more?ART_MORE:action==DISPLAY_SCALE?ART_SCALE:ART_ADVICE;
            const int mode=action==DISPLAY_SCALE && playable?peel::lab::scaleMode(prefs):0;
            infoCard(more?display_renderer()->name:game.title,appGoal(art,words.lang),display_action_name(action,words.lang),
                action==DISPLAY_SCALE && playable?peel::lab::modeTitles[mode].get(words.lang):openLabel,
                gold,display_action_help(action,words.lang),[&]{appPicture(art,mode);});
            label(0,!more && !playable?tr({"Select a game first","게임을 먼저 선택하세요","请先选择游戏","請先選擇遊戲"}):
                tr({"Press A to open","A를 눌러 여세요","按 A 打开","按 A 開啟"}),0,402,18,muted,598,true);
        }
        else if(calibration)stickPanel(words,model->preview);
        else if(buttons){
            peel::ButtonEditor preview;
            preview.start(prefs,game.title);
            drawButtons(preview,words.lang,true);
        }
        else {
        const char* help=prefs.row==1?fit_help(prefs.index(1,prefs.local),words.lang):opt.help.get(words.lang);
        if(mods) help=prefs.modHelp(words.lang);
        infoCard(perGame?game.title:string(scope),graphicsGoal(prefs.row,words.lang),opt.name.get(words.lang),prefs.value(prefs.row,words.lang),gold,help,
            [&]{graphicDiagram(prefs.row,mods?prefs.shared.profile!=".off" && !prefs.shared.root.empty():prefs.index(prefs.row,prefs.local));});
        const char* hint = tr({"Saved automatically. Applies on launch.","자동 저장되며 게임을 시작할 때 적용됩니다.","自动保存，游戏启动时生效。","自動儲存，遊戲啟動時生效。"});
        if (prefs.row==peel::themeRow)
            hint=tr({"Applies immediately. X restores Dark.","즉시 적용됩니다. X로 다크 테마를 복원합니다.","立即生效。按 X 恢复深色。","立即生效。按 X 恢復深色。"});
        if (prefs.row==peel::interfaceRow)
            hint = tr({"Applies immediately. X restores System Default.","즉시 적용됩니다. X를 누르면 시스템 언어로 돌아갑니다.","立即生效。按 X 恢复跟随系统。","立即生效。按 X 恢復跟隨系統。"});
        if (!shared && prefs.local)
            hint = tr({"* Game override    X  Use global value","* 게임별 설정    X  전체 설정 따르기","* 游戏专用    X  跟随全局","* 遊戲專用    X  跟隨全域"});
        if ((peel::gameGraphics(prefs.row) || presentation_row(prefs.row)) && prefs.local)
            hint=tr({"Next launch   ·   X  Use global value","다음 실행 시 적용   ·   X  전체 설정 따르기","下次启动   ·   X  跟随全局","下次啟動   ·   X  跟隨全域"});
        if (prefs.local && prefs.gameDefault(prefs.row))
            hint=tr({"Next launch   ·   X  Use game default","다음 실행 시 적용   ·   X  게임 기본값 사용","下次启动   ·   X  使用游戏默认","下次啟動   ·   X  使用遊戲預設"});
        if (shared) hint=tr({"All games   ·   Next launch","전체 게임 적용   ·   다음 실행 시 적용","所有游戏   ·   下次启动","所有遊戲   ·   下次啟動"});
        if ((peel::gameGraphics(prefs.row) || prefs.row==DISPLAY_LOOKAHEAD || prefs.hasPreset(prefs.row)) && !prefs.local &&
            (peel::graphicsOverride(prefs.game,prefs.row)>=0 || prefs.gameDefault(prefs.row)) && !empty)
            hint=tr({"This game has its own value. Press Y to edit.","이 게임에 별도 설정이 있습니다. Y로 확인하세요.","此游戏有单独设置。按 Y 查看。","此遊戲有單獨設定。按 Y 查看。"});
        const bool modPath=mods && !prefs.shared.root.empty();
        if (mods) {
            if (modPath) {
                label(0,prefs.shared.root,0,382,17,prefs.shared.profileHeader?gold:paper,600,true);
                hint=prefs.shared.profile==".off" ?
                    tr({"Mods off   ·   Left / Right  Choose profile","모드 꺼짐   ·   좌우로 프로필 선택","模组已关   ·   左右选择配置","模組已關   ·   左右選擇設定"}) :
                    tr({"X  Turn off for this game","X  이 게임의 모드 끄기","X  关闭当前游戏的模组","X  關閉目前遊戲的模組"});
            } else hint=tr({"Title ID unavailable","타이틀 ID를 읽을 수 없습니다","无法读取游戏 ID","無法讀取遊戲 ID"});
        }
        const bool locale=peel::consoleLocale(prefs.row) && !empty;
        if (locale) {
            const bool own=prefs.customLocale(prefs.row);
            label(0,prefs.launchLocale(words.lang),0,382,20,own?gold:paper,596,true);
            if (prefs.local)
                hint=own?tr({"Game override   ·   X  Use global","게임별 설정   ·   X  전체 설정 따르기","游戏专用   ·   X  跟随全局","遊戲專用   ·   X  跟隨全域"}):
                         tr({"Using global setting   ·   Y  Edit global","전체 설정 사용 중   ·   Y  전체 설정 편집","跟随全局   ·   Y  编辑全局","跟隨全域   ·   Y  編輯全域"});
            else
                hint=own?tr({"Game override   ·   Press Y then X to clear","게임별 설정 우선   ·   Y로 전환 후 X로 해제","游戏专用设置优先   ·   先按 Y 再按 X 恢复全局","遊戲專用設定優先   ·   先按 Y 再按 X 恢復全域"}):
                         tr({"Y  Set for this game only","Y  이 게임만 설정","Y  仅设置当前游戏","Y  僅設定目前遊戲"});
        }
        if (prefs.failed) hint = tr({"Save failed. Check the card.","저장 실패. SD 카드를 확인하세요.","保存失败，请检查 SD 卡。","儲存失敗，請檢查 SD 卡。"});
        const char* tip=setting_guide(peel_setting_marks[prefs.row],words.lang);
        const int why=prefs.blocked(prefs.row);
        if(why)tip=setting_block_text(why,words.lang);
        if(tip && !locale && !modPath && !prefs.failed) {
            box(0,22,380,596,40,10,why?0x303038:0x523522);
            mark(0,39,389,21,why?MARK_LOCK:MARK_ADVICE,why?paper:gold);
            rowText(0,tip,73,380,40,18,why?paper:gold,525);
            rowText(0,hint,22,427,38,17,muted,596,1);
        } else label(0, hint, 0, (locale||modPath)?424:402, 18, prefs.failed ? 0xff7268 : muted, 598, true);
        }
        const int group=prefs.section(), first=prefs.first(group);
        using S=peel::SettingsLayout;
        settingTabs(words,group);
        int rendererSection=display_renderer_section(group);
        if(rendererSection>0) {
            box(1,22,64,311,30,9,0x24252d);
            auto caption=string(display_action_name(DISPLAY_MORE,words.lang))+"    "+std::to_string(rendererSection)+" / "+std::to_string(display_advanced_count());
            rowText(1,caption,48,64,30,15,paper,258,1);
            if(display_has_pager(rendererSection))pagerKeys();
        } else if(prefs.paged()) {
            box(1,22,64,311,30,9,0x24252d);
            auto caption=string(tr({"System","시스템","系统","系統"}))+"    "+std::to_string(prefs.pageStart(appRow)/S::pageRows+1)+" / "+
                std::to_string((prefs.systemRows()+S::pageRows-1)/S::pageRows);
            rowText(1,caption,48,64,30,15,paper,258,1);
            pagerKeys();
        } else rowText(1,tr({"L / R   Switch tab","L / R   탭 이동","L / R   切换","L / R   切換"}),28,64,30,15,muted,259);
        int scopeX=rendererSection>0?344:S::scope;
        if(action==DISPLAY_MORE)rowText(1,display_tab_title(TAB_GRAPHICS,words.lang),scopeX,64,30,15,muted,616-scopeX,2);
        else if(shared || empty || calibration || action)rowText(1,calibration?tr({"All games","전체 게임","所有游戏","所有遊戲"}):scope,scopeX,64,30,15,muted,616-scopeX,2);
        else rowText(1,prefs.local?tr({"Y   All games","Y   전체 설정","Y   全局设置","Y   全域設定"}):
            tr({"Y   This game","Y   게임별 설정","Y   游戏设置","Y   遊戲設定"}),scopeX,64,30,15,paper,616-scopeX,2);
        const int pitch=prefs.pitch(),rowHeight=pitch-prefs.rowGap();
        int shift=group==3?2:0;
        const int from=prefs.pageStart(appRow);
        auto shown=[&](int line){return !prefs.paged() || (line>=from && line<from+S::pageRows);};
        // The row gaps remain inert. Group related rows on one quiet surface.
        const int options=prefs.visibleCount(group);
        const int count=prefs.paged()?std::min(S::pageRows,prefs.systemRows()-from):
            options+shift+display_action_count(group)+(appSettings?prefs.systemExtras():0);
        auto groupRows=[&](int start,int n) {
            if(n<=0)return;
            int y=S::list+start*pitch;
            box(1,22,y,596,n*pitch-prefs.rowGap(),14,0x222328);
            for(int i=1;i<n;i++)box(1,69,y+i*pitch-4,529,1,0,0x393a44);
        };
        int split=shift?shift:display_action_count(group)?options:count;
        groupRows(0,split);
        groupRows(split,count-split);
        if(shift) {
            if(calibration)box(1,22,S::list,596,rowHeight,12,gold);
            mark(1,38,S::list+(rowHeight-21)/2,21,MARK_CALIBRATE,calibration?ink:muted);
            rowText(1,tr({"Calibrate left stick","왼쪽 스틱 보정","校准左摇杆","校準左搖桿"}),69,S::list,rowHeight,18,calibration?ink:paper,450);
            arrow(580,S::list+(rowHeight-16)/2,16,true,calibration?ink:muted);
            int top=S::list+pitch;
            if(buttons)box(1,22,top,596,rowHeight,12,gold);
            mark(1,38,top+(rowHeight-21)/2,21,MARK_MAPPING,buttons?ink:muted);
            rowText(1,peel::buttonTitle(words.lang),69,top,rowHeight,18,buttons?ink:paper,450);
            arrow(580,top+(rowHeight-16)/2,16,true,buttons?ink:muted);
        }
        static_assert(sizeof(peel_setting_marks)/sizeof(*peel_setting_marks)==peel::sections[5]);
        auto row = rnds::paintMask(px(596), px(rowHeight), px(12));
        for (int line=0;line<prefs.visibleCount(group);++line) {
            if(!shown(line))continue;
            int i=prefs.rowAt(group,line);
            auto& o = peel::options[i];
            bool active = !action && i == prefs.row && !calibration && !buttons && !appRow;
            bool custom = prefs.local && (peel::consoleLocale(i) ? prefs.customLocale(i) :
                !peel::sharedGraphics(i) && prefs.game.count(o.key));
            int top=S::list+(line-from+shift)*pitch;
            if(active)draw(1,row,px(22),px(top),gold);
            mark(1,38,top+(rowHeight-21)/2,21,peel_setting_marks[i],active?ink:muted);
            const auto plain=prefs.blocked(i)?muted:paper;
            rowText(1, string(custom ? "* " : "") + o.name.get(words.lang), 69, top,rowHeight, 18, active ? ink : plain, 280);
            auto title = prefs.value(i,words.lang);
            if (i==peel::modRow && prefs.shared.root.empty()) {
                rowText(1,title,378,top,rowHeight,18,active ? ink : muted,198,1);
                continue;
            }
            arrow(358, top+(rowHeight-16)/2, 16, false, active ? ink : muted);
            arrow(580, top+(rowHeight-16)/2, 16, true, active ? ink : muted);
            rowText(1,title,378,top,rowHeight,18,active ? ink : plain,198,1);
        }
        for(int j=0;j<display_action_count(group);++j) {
            int line=prefs.visibleCount(group)+j,a=display_action(group,line);
            int top=S::list+line*pitch;
            bool on=action==a,enabled=playable || a==DISPLAY_MORE;
            auto fg=on?ink:enabled?paper:muted;
            if(on)draw(1,row,px(22),px(top),gold);
            mark(1,38,top+(rowHeight-21)/2,21,actionIcon(a),on?ink:muted);
            rowText(1,display_action_name(a,words.lang),69,top,rowHeight,18,fg,290);
            const char *value=!enabled?"—":a==DISPLAY_SCALE?peel::lab::modeTitles[peel::lab::scaleMode(prefs)].get(words.lang):openLabel;
            rowText(1,value,378,top,rowHeight,17,on?ink:muted,198,1);
            if(enabled)arrow(580,top+(rowHeight-16)/2,16,true,on?ink:muted);
        }
        if(appSettings)for(int n=1;n<=prefs.systemExtras();n++){
            int line=peel::sections[3]-first+n-1;
            if(!shown(line))continue;
            int top=S::list+(line-from)*pitch;
            bool active=appRow==n;
            if(active)draw(1,row,px(22),px(top),gold);
            mark(1,38,top+(rowHeight-21)/2,21,appMark(n),active?ink:muted);
            rowText(1,string((prefs.isMii(n)?(prefs.local && prefs.game.count("peel_mii")):fontSettings && !peel::GameFonts::selected(prefs).empty())?"* ":"")+appName(n),69,top,rowHeight,18,active?ink:paper,280);
            arrow(358,top+(rowHeight-16)/2,16,false,active?ink:muted);
            arrow(580,top+(rowHeight-16)/2,16,true,active?ink:muted);
            rowText(1,appValue(n),378,top,rowHeight,18,active?ink:paper,198,1);
        }
        cardButton(S::back,S::top,S::side,S::height,"B",tr({"Back","뒤로","返回","返回"}));
        if(action) {
            if(playable || action==DISPLAY_MORE)cardButton(S::center,S::top,S::span,S::height,"A",openLabel);
        }
        else if(rendererSection>=0 && !display_has_pager(rendererSection))cardButton(S::center,S::top,S::span,S::height,"START",tr({"Performance data","성능 학습 기록","性能记录","效能紀錄"}));
        else if(rendererSection>0) {
            cardButton(S::center,S::top,S::half,S::height,"START",tr({"Perf data","성능 기록","性能记录","效能紀錄"}));
            cardButton(S::credits,S::top,S::half,S::height,"SELECT",tr({"Next","다음","下一页","下一頁"}));
        }
        else if (group==2) {
            cardButton(S::center,S::top,S::half,S::height,"START",tr({"Updates","업데이트","更新","更新"}));
            cardButton(S::credits,S::top,S::half,S::height,"SELECT",tr({"Credits","크레딧","致谢","致謝"}));
        }
        else if (group==3) {
            cardButton(S::center,S::top,S::half,S::height,"START",tr({"Tools","관리","管理","管理"}));
            cardButton(S::credits,S::top,S::half,S::height,"SELECT",tr({"Calibrate","스틱 보정","校准","校準"}));
        }
        else if(mods && !prefs.shared.root.empty() && !empty && (!model || !model->package()))
            cardButton(S::center,S::top,S::span,S::height,"SELECT",tr({"Profiles","모드 목록","配置列表","設定清單"}));
        else if (!group && !empty && !strcasecmp(game.file.extension().c_str(),".cia")) cardButton(S::center,S::top,S::span,S::height,"START","CIA");
        else if (!group && !empty && !mods) cardButton(S::center,S::top,S::span,S::height,"A",tr({"Change","변경","更改","變更"}));
        else rowText(1,tr({"Left / Right  Change","좌우  변경","左右  调整","左右  調整"}),166,S::top,S::height,17,muted,308,1);
        if(!action && !calibration && !buttons)cardButton(S::reset,S::top,S::side,S::height,"X",tr({"Reset","초기화","重置","重設"}));
        if(model && model->vulkan.open) {
            motion={};tabSlide={};nextTick=0;
            PainterTarget target{this,false};
            auto scope=prefs.local?VULKAN_GAME:playable?VULKAN_GLOBAL:VULKAN_NO_GAME;
            vulkan_draw(menuPainter(target),words.lang,scope,panels[1].data(),h);
            return;
        }
        auto now=ticks();
        peel_aim(&motion,0,S::list+(rowHeight-23)/2+pitch*(calibration?0:buttons?1:(model?model->settingsLine():prefs.position())+shift+appRow-from),now,animations);
        labMotion(now);
    }


    Artwork artwork;
    void box(int s,int x,int y,int width,int height,int radius,uint32_t color) {
        // Full-width cards and rules reach the same margins on a wide upper panel.
        if(!s && !nudge && x>=0 && ((x<=24 && x+width>=616) || (height<=2 && x<=50 && x+width>=590))) {
            width+=2*side();x-=side();
        }
        auto mask=rnds::paintMask(px(width),px(height),px(radius));
        draw(s,mask,px(x),px(y),color);
    }
    void picture(int s,const rnds::Bitmap& b,int x,int y,int side,int radius) {
        if(b.empty()) return;
        const int n=px(side);
        auto image=b.w<=64 ? rnds::resizeNearest(b,n,n) : rnds::resize(b,n,n);
        auto mask=rnds::paintMask(n,n,px(radius));
        for (int i=0;i<n*n;i++) image.px[i*4+3]=image.px[i*4+3]*mask.px[i]/255;
        draw(s,image,px(x),px(y));
    }
    void textAt(int s,const string& said,int x,int y,int size,uint32_t c,int width,int align=0) {
        const string str=bare(said);
        x+=edge(s,x,width,align);
        int fit=size;
        auto line=fitLine(str,fit,width);
        y+=(size-fit)/2;
        rnds::TextStyle style{font,float(px(fit))};
        auto text=rnds::renderLine(line,style,1,font->ascent(style.size));
        int left=px(x)+int((px(width)-line.width)*align/2);
        draw(s,text.bmp,left-text.padX,px(y)-text.padY,c);
    }
    // Filled paths in panel coordinates. Supersample the small controls only.
    void shape(int s,int x,int y,int size,const vector<std::pair<float,float>>& vertices,uint32_t color) {
        int n=px(size);
        rnds::Bitmap b;
        b.w=b.h=n; b.alpha=true; b.px.resize(n*n);
        for (int j=0;j<n;j++) for (int i=0;i<n;i++) {
            int count=0;
            for(float fy:{.25f,.75f}) for(float fx:{.25f,.75f}) {
                float u=(i+fx)/n, v=(j+fy)/n;
                bool inside=false;
                auto a=vertices.back();
                for(auto z:vertices) {
                    if ((a.second>v)!=(z.second>v) &&
                        u<(z.first-a.first)*(v-a.second)/(z.second-a.second)+a.first) inside=!inside;
                    a=z;
                }
                count+=inside;
            }
            b.px[j*n+i]=255*count/4;
        }
        draw(s,b,px(x),px(y),color);
    }
    void star(int s,int x,int y,int size,uint32_t c) {
        shape(s,x,y,size,{{.5f,0},{.65f,.32f},{1,.37f},{.75f,.62f},{.81f,.98f},
          {.5f,.81f},{.19f,.98f},{.25f,.62f},{0,.37f},{.35f,.32f}},c);
    }
    // L2 and R2 turn the page. Where only touch is used the arrows stand alone.
    void pagerKeys() {
        arrow(36,73,12,false,muted);arrow(308,73,12,true,muted);
        if(touch)return;
        rowText(1,"L2",54,64,30,14,muted,24);
        rowText(1,"R2",278,64,30,14,muted,24,2);
    }
    void arrow(int x,int y,int size,bool right,uint32_t c) {
        vector<std::pair<float,float>> points={{.62f,.05f},{.77f,.2f},{.47f,.5f},{.77f,.8f},{.62f,.95f},{.17f,.5f}};
        if (right) for(auto& p:points) p.first=1-p.first;
        shape(1,x,y,size,points,c);
    }
    void badge(int s,int x,int y,const string& key) {
        if(touch) return;
        box(s,x,y,24,22,6,0x393b44);
        rowText(s,key,x,y,22,14,paper,24,1);
    }
    void header(int total) {
        const int l=-side();
        picture(0,logo,24+l,16,40,10);
        rowText(0,"Peel",75+l,16,40,25,paper,65);
        Nudge right(*this,side());
        auto now=time(nullptr);
        char clock[12]={};
        std::strftime(clock,sizeof clock,"%H:%M",std::localtime(&now));
        rowText(0,clock,500,16,40,17,paper,116,2);
        std::error_code ec;
        for(const auto& e:fs::directory_iterator("/sys/class/power_supply",ec)) {
            string type;
            int level;
            if(std::ifstream(e.path()/"type")>>type && type=="Battery" &&
               std::ifstream(e.path()/"capacity")>>level && level>=0 && level<=100) {
                rowText(0,std::to_string(level)+"%",414,16,40,15,muted,75,2);
                box(0,497,29,26,14,4,muted);
                box(0,499,31,22,10,2,ink);
                box(0,524,33,2,6,1,muted);
                if(level>0) box(0,500,32,std::max(1,level/5),8,1,level<15?0xff7166:paper);
                break;
            }
        }
        if (total) {
            const auto count=std::to_string(total);
            nudge=l;
            box(0,142,25,54,23,11,0x303038);
            rowText(0,count,142,25,23,14,muted,54,1);
        }
    }
    void keyboard(const Labels& words,const Catalog& m) {
        auto tr=[&](peel::Text t){return string(t.get(words.lang));};
        keyboard(words,m.search,m.query,tr({"Search titles","제목 또는 초성 검색","搜索游戏名","搜尋遊戲名稱"}),
                 tr({"Title characters","제목 글자 / 초성","标题字符","標題字元"}),!m.empty() || m.query.empty());
    }
    // Shared with the cheat search, which holds no names: its START always shows results.
    void keyboard(const Labels& words,const TitleSearch& kb,const string& query,const string& hint,const string& more,bool valid) {
        auto tr=[&](peel::Text t){return t.get(words.lang);};
        auto key=[&](int x,int y,int width,int height,const string& text,bool highlight=false,int size=17) {
            box(1,x,y,width,height,12,highlight?gold:0x292a33);
            lineText(1,text,x+3,y,height,size,highlight?ink:paper,width-6,1);
        };
        box(1,22,18,431,57,14,0x202128);
        lineText(1,query.empty()?hint:query,40,18,57,21,query.empty()?muted:paper,398);
        key(464,18,154,57,tr({"X   Delete","X   지우기","X   退格","X   退格"}));
        int pg=kb.cursor/TitleSearch::page;
        if (kb.pages()>1) {
            key(22,88,82,44,"L"); key(536,88,82,44,"R");
            auto subtitle=pg==0?string(tr({"ABC / 123","영문 / 숫자","字母 / 数字","字母 / 數字"})):more;
            rowText(1,subtitle+"     "+std::to_string(pg+1)+" / "+std::to_string(kb.pages()),110,88,44,16,muted,420,1);
        } else rowText(1,tr({"D-pad to move   A to type","방향키로 이동   A로 입력","方向键移动   A 输入","方向鍵移動   A 輸入"}),24,88,44,16,muted,592,1);
        for(int i=0;i<TitleSearch::page;++i) {
            int j=pg*TitleSearch::page+i;
            if(j>=int(kb.alphabet.size())) break;
            key(25+i%9*65,146+i/9*58,59,51,TitleSearch::utf8(kb.alphabet.substr(j,1)),j==kb.cursor,21);
        }
        key(22,391,158,65,tr({"B   Cancel","B   취소","B   取消","B   取消"}));
        key(190,391,152,65,tr({"Y   Clear","Y   전체 삭제","Y   清空","Y   清除"}));
        key(352,391,266,65,valid?tr({"START   Show results","START   결과 보기","START   查看结果","START   查看結果"}):
            tr({"No matches","검색 결과 없음","未找到游戏","找不到遊戲"}),valid);
    }
    #include "shelf.h"
    #include "play-card/library-card.h"
    #include "updates-view.h"
    #include "cheat-entry-view.h"
    #include "tools-view.h"
    #include "play-card/start-view.h"
    #include "session-view.h"
    #include "mii-view.h"
    #include "play-card/learning-view.h"

#include "install-view.h"
    void render(const Labels& words, const Catalog& m) {
        auto tr=[&](peel::Text t){return t.get(words.lang);};
        const char* tabs[]={tr({"All","전체","全部","全部"}),
            tr({"Recent","최근 실행","最近运行","最近執行"}),tr({"Favorites","즐겨찾기","收藏","收藏"}),
            tr({"Homebrew","홈브루","自制软件","自製軟體"}),tr({"Install","설치","安装","安裝"})};
        const int n=int(m.visible.size());
        const int page=m.page(), start=m.cursor/page*page;
        constexpr uint32_t card=0x24252d;
        for(auto& panel:panels) std::fill(panel.begin(),panel.end(),ui(ink));
        tabSlide={};
        if (!m.lab.open || !m.cardOpen || m.empty()) motion={};
        if(m.renaming && (m.typing==3 || m.typing==4)){renameView(words,m);return;}
        if(m.mi.page){miiView(words,m);return;}
        if (m.tools.open) { if(m.renaming)renameView(words,m);else toolsView(words,m); return; }
        if(m.learning.open){learningView(words,m);return;}
        if(m.session.page){sessionView(words,m);return;}
        if (m.welcome || m.resume>=0) { startView(words,m); return; }
        if (m.cardOpen && !m.empty()) { playCard(words,m); return; }
        if(!m.searching) {
            box(1,m.tabX()-3,18,m.tabCount()*Catalog::tabStep+6,56,15,0x202128);
            arrow(43,36,20,false,muted); arrow(577,36,20,true,muted);
            for(int i=0;i<m.tabCount();i++) {
                int x=m.tabX()+i*Catalog::tabStep;
                if(i==m.tab) box(1,x,24,Catalog::tabStep,44,12,0x483222);
                rowText(1,tabs[i],x+3,24,44,16,i==m.tab?gold:muted,Catalog::tabStep-6,1);
            }
        }
        if(m.installing()){installList(words,m);return;}
        resetTitles(m.searching?-1:m.index());
        header(m.playable);
        if (m.updates.state==Updates::Available) {
            box(0,267,19,167,36,12,0x503420);
            rowText(0,string(tr({"Update ","업데이트 ","更新 ","更新 "}))+m.updates.latest,271,19,36,15,gold,159,1);
        }
        auto heading=string(tabs[m.tab]);
        if(m.searching || !m.query.empty()) heading+="   /   "+std::to_string(n)+"   "+m.query;
        textAt(0,heading,25,78,22,paper,402);
        {
            // Right aligned with the clock above and the line below.
            const string hint=m.searching?tr({"Keys","문자 전환","键盘","鍵盤"}):tr({"Switch tab","탭 이동","切换标签","切換標籤"});
            int fit=15;
            const int right=616+side(), left=right-std::min(110,int(std::ceil(fitLine(hint,fit,110).width/scale)));
            badge(0,left-65,82,"L");
            badge(0,left-35,82,"R");
            if(!touch) rowText(0,hint,left,82,22,15,muted,right-left+1);
        }
        box(0,24,116,592,2,1,0x313138);
        box(0,24-side(),115,64,3,1,gold);
        if (m.empty()) {
            picture(0,logo,277,181,86,20);
            const char* blank[]={tr({"Your library is empty","게임을 추가해 주세요","还没有游戏","還沒有遊戲"}),
                tr({"Nothing launched yet","최근 실행한 게임이 없습니다","暂无记录","暫無記錄"}),
                tr({"No favorites yet","즐겨찾기가 비어 있습니다","暂无收藏","暫無收藏"}),
                tr({"No homebrew found","홈브루가 없습니다","没有自制软件","沒有自製軟體"})};
            textAt(0,m.query.empty()?blank[m.tab]:tr({"No matches","검색 결과 없음","未找到游戏","找不到遊戲"}),24,290,23,paper,592,1);
            textAt(0,!m.query.empty()?tr({"Try another title.","다른 검색어를 입력하세요.","请更换搜索词。","請更換搜尋詞。"}):m.tab==0 ?
#ifdef PEEL_GAME_FOLDERS
                tr({"Use roms/3ds, or choose a folder in SCREEN > Game folders.","roms/3ds에 게임을 넣거나 화면 > 게임 폴더에서 폴더를 고르세요.","请将游戏放入 roms/3ds，或在 SCREEN > Game folders 中选择文件夹。","請將遊戲放入 roms/3ds，或在 SCREEN > Game folders 中選擇資料夾。"}) :
#else
                words.hint :
#endif
                m.tab==2 ? tr({"Press Y on a game to add it.","게임을 선택하고 Y를 눌러 추가하세요.","选择游戏后按 Y 收藏。","選擇遊戲後按 Y 收藏。"}) :
#ifdef PEEL_GAME_FOLDERS
                m.tab==Catalog::homebrews ? tr({"Put .3dsx files in roms/3ds or in a game folder of yours.","roms/3ds나 직접 고른 게임 폴더에 .3dsx 파일을 넣으세요.","将 .3dsx 放入 roms/3ds 或您选择的游戏文件夹。","將 .3dsx 放入 roms/3ds 或您選擇的遊戲資料夾。"}) :
#else
                m.tab==Catalog::homebrews ? tr({"Put .3dsx files in roms/3ds on either card.","SD 카드의 roms/3ds 폴더에 .3dsx 파일을 넣으세요.","将 .3dsx 放入任一张卡的 roms/3ds。","將 .3dsx 放入任一張卡的 roms/3ds。"}) :
#endif
                tr({"Launch a game to see it here.","게임을 실행하면 여기에 표시됩니다.","启动的游戏会显示在这里。","啟動的遊戲會顯示在這裡。"}),18,336,16,muted,604,1);
#ifdef PEEL_GAME_FOLDERS
            if(GameFolders::incomplete)textAt(0,tr({"A game folder could not be read completely.","다 읽지 못한 게임 폴더가 있습니다.","有游戏文件夹未能完整读取。","有遊戲資料夾未能完整讀取。"}),18,368,16,gold,604,1);
#endif
        }
        if(n) paintShelf(m,start,true);
        if(n) {
            const int foot=topUnits()-37;
            int pages=(n+page-1)/page, current=start/page;
            if(pages>1 && pages<=12) {
                int x=320-(pages*14+12)/2;
                for(int i=0;i<pages;i++) {
                    box(0,x,foot+7,i==current?22:7,7,3,i==current?gold:0x474852);
                    x+=i==current?29:14;
                }
            }
#ifdef PEEL_GAME_FOLDERS
            if(!m.searching && GameFolders::incomplete) textAt(0,tr({"Check Game folders","게임 폴더 확인 필요","请检查游戏文件夹","請檢查遊戲資料夾"}),25,foot,15,gold,206);
            else
#endif
            if(!m.searching && touch) textAt(0,tr({"Tap twice to play","두 번 누르면 실행","点两次启动","點兩次啟動"}),25,foot,15,muted,206);
            else if(!m.searching && !cornerUsed()) textAt(0,tr({"D-pad   Select","방향키   게임 선택","方向键   选择","方向鍵   選擇"}),25,foot,14,muted,206);
            textAt(0,std::to_string(current+1)+" / "+std::to_string(pages),486,foot,15,muted,128,2);
        }

        if(m.searching) { keyboard(words,m); return; }
        // Touch panel: compact filter bar, selection, two per-game controls and launch.
        bool canContinue=false;
        if(m.empty()) {
            box(1,22,90,596,236,22,card);
            if (m.tab==2) star(1,300,144,40,gold);
            else picture(1,logo,298,142,44,10);
            textAt(1,tabs[m.tab],27,207,24,paper,586,1);
        } else {
        auto& game=m.games[m.index()];
        // Leave the selected game unboxed so its artwork and title lead.
        slot_info quick{};
        int quickMode=m.currentQuickMode(quick);
        bool autoState=quickMode>=0;
        auto latest=autoState?&quick:m.hasSlots()?&m.slots.item[m.slots.latest]:nullptr;
        bool showSave=false;
        if(latest){
            slot_picture pic{};
            showSave=slot_picture_read(latest,&pic) && (!autoState || int(pic.mode)==quickMode);
            if(showSave){
                draw(1,rnds::resize(Catalog::previewImage(pic),px(107),px(64)),px(32),px(103));
                textAt(1,string(latest->date).size()==16?string(latest->date).substr(5):"—",30,176,14,gold,111,1);
            }
        }
        canContinue=autoState && showSave;
        if(!showSave){
            if(!game.builtIn) picture(1,artwork.get(m.index(),game,m.keys[m.index()]),40,108,92,16);
            else picture(1,logo,40,108,92,16);
        }
        string type=game.file.extension().string().substr(1);
        for(auto& c:type) c=char(std::toupper((unsigned char)c));
        auto origin=game.builtIn?words.bundled:
#ifdef PEEL_GAME_FOLDERS
            GameFolders::own(game.source)?string(tr({"Folder","폴더","文件夹","資料夾"}))+"   /   "+type:
#endif
            game.source.substr(0,4)+"   /   "+type;
        title(1,game.title,151,102,25,352,paper,ink);
        rowText(1,origin,152,140,28,15,muted,136);
        badge(1,303,143,"F");
        const int fromF=touch?303:336;
        rowText(1,m.package()?tr({"CIA details","CIA 정보","CIA 详情","CIA 詳情"}):tr({"Play card","플레이 카드","游玩卡片","遊玩卡片"}),fromF,140,28,15,paper,163);
        auto folder=game.builtIn?string("Peel"):game.file.extension()==".app"?tr({"Installed","설치됨","已安装","已安裝"}):
#ifdef PEEL_GAME_FOLDERS
            GameFolders::own(game.source)?GameFolders::folder(game.source):
#endif
            (fs::path("roms/3ds")/fs::path(game.source.size()>=9?game.source.substr(9):game.source).parent_path()).string();
        if (!m.played.empty()) {
            string summary=m.played+"   ·   "+m.lastPlayed;
            if (m.lastFPS>0) summary+="   ·   "+std::to_string((m.lastFPS+5)/10)+" FPS";
            rowText(1,summary,152,173,28,15,muted,358);
        } else rowText(1,folder,152,173,28,15,muted,355);
        if(!game.builtIn) {
            star(1,552,139,30,m.star(m.index())?0xffc44d:0x82838d);
        }
        box(1,22,234,596,92,16,card);
        box(1,319,252,2,56,1,0x393a44);
        for(int i=0;i<2;i++) {
            int x=22+i*306;
            auto& o=peel::options[i];
            bool custom=m.prefs.game.count(o.key);
            rowText(1,string(custom?"* ":"")+o.name.get(words.lang),x+14,244,26,15,muted,262,1);
            rowText(1,o.choices[m.prefs.index(i,true)].title.get(words.lang),x+35,267,43,22,paper,220,1);
            arrow(x+17,272,17,false,muted);
            arrow(x+256,272,17,true,muted);
        }
        }
        auto action=canContinue?tr({"Quick resume","빠른 이어하기","快速继续","快速繼續"}):m.empty()?tabs[m.tab?0:Catalog::homebrews]:
            m.builtIn()?tr({"Run test","테스트 실행","运行测试","執行測試"}):
            m.package()?tr({"Review CIA","CIA 확인","查看 CIA","查看 CIA"}):tr({"Play","게임 실행","启动游戏","啟動遊戲"});
        launchRow(words,m,action);
        banana::Damage ignored[2]{};
        animate(ticks(),ignored);
        badge(1,26,438,"B");
        if(!touch || !m.query.empty()) rowText(1,m.query.empty()?tr({"Back","뒤로","返回","返回"}):tr({"Clear","해제","清除","清除"}),60,438,22,15,muted,94);
        if(!m.failed && !m.prefs.failed) {
            const auto search=tr({"Search","게임 검색","搜索","搜尋"});
            int size=15;
            int start=320-(70+int(fitLine(search,size,170).width/scale))/2;
            if(touch) {
                box(1,167,426,298,42,13,0x25262e);
                rowText(1,search,167,426,42,17,paper,298,1);
            } else {
                box(1,start,438,61,22,6,0x393b44);
                rowText(1,"SELECT",start,438,22,13,paper,61,1);
                rowText(1,search,start+70,438,22,size,muted,170);
            }
        }
        if(m.failed || m.prefs.failed)
            rowText(1,tr({"Save failed","저장 실패","保存失败","儲存失敗"}),160,438,22,15,0xff8270,450,2);
        else if (m.updates.state==Updates::Available) {
            box(1,466,426,155,42,13,0x503420);
            rowText(1,tr({"Updates","업데이트","更新","更新"}),466,438,22,16,gold,155,1);
        } else if(!touch && !m.empty() && !m.builtIn()) {
            badge(1,489,438,"Y");
            rowText(1,tabs[2],521,438,22,15,muted,115);
        }
    }
};
