// SPDX-License-Identifier: GPL-3.0-or-later
#define main library_main
#include "library.cpp"
#undef main
#include <cassert>
#include <sys/resource.h>
// Check the painted glyphs at both panel sizes. Font metrics alone miss
// differences between the Latin, Korean and fallback faces.
static void checkInkCenter(const View& view,int panel,int x,int y,int width,int height) {
    const auto& pixels=view.panels[panel];
    const int left=view.px(x), top=view.px(y);
    const int right=left+view.px(width), bottom=top+view.px(height);
    assert(left>=0 && top>=0 && right<=view.w && bottom<=view.h);
    int first=bottom, last=top;
    // Skip the selection border in design units at either panel scale.
    const int inset=view.px(4);
    for(int j=top+inset;j<bottom-inset;++j) {
        for(int i=left;i<right;++i) {
            if(((pixels[j*view.w+i]>>16)&255)<125) continue;
            first=std::min(first,j);
            last=std::max(last,j);
            break;
        }
    }
    assert(first>top+inset && last<bottom-inset-1 && first<=last);
    assert(std::abs((first+last+1)-(top+bottom))<=3);
}

#include "test-lab.h"
#include "test-advice.h"
#include "test-learning.h"
#include "test-session-tools.h"
#include "test-fonts.h"
#include "test-console.h"
// Compare actual glyph ink with layout advances so a fallback scale mismatch
// fails even when the entire string still fits inside its label.
static void checkChineseSpacing(const View& v, const char* label, int size) {
    rnds::TextStyle style{v.font,float(v.px(size))};
    auto line=rnds::layoutLine(rnds::utf8to32(label),style);
    int previous=-2;
    for(size_t i=0;i<line.text.size();++i) {
        auto glyph=rnds::layoutLine(line.text.substr(i,1),style);
        auto text=rnds::renderLine(glyph,style,1,v.font->ascent(style.size));
        const auto& b=text.bmp;
        int left=b.w,right=-1;
        for(int y=0;y<b.h;++y)for(int x=0;x<b.w;++x)if(b.px[y*b.w+x]) {
            left=std::min(left,x);
            right=std::max(right,x);
        }
        int origin=int(line.x[i])-text.padX;
        assert(left<=right && origin+left>previous+1);
        previous=origin+right;
    }
    assert(previous<line.width);
}

int main() {
    {
        using namespace peel;
        for(int cue=1;cue<=5;++cue) {
            auto tone=synth(static_cast<Cue>(cue));
            assert(tone.size()>500 && tone.size()<8200);
            CuePlayer p;
            p.prime();p.start(tone);
            size_t offset=0;
            int peak=0;
            while(!p.finished()) {
                int16_t block[960];
                p.render(block,480);
                // Driver accepts only part of a write. Re-render after an EAGAIN too.
                int16_t retry[960];p.render(retry,480);
                assert(!memcmp(block,retry,sizeof block));
                size_t n=std::min<size_t>(67,tone.size()+480-offset);
                for(size_t j=0;j<n;++j) {
                    int s=block[2*j];
                    assert(s==block[2*j+1] && s==(offset+j<480?0:tone[offset+j-480]));
                    peak=std::max(peak,std::abs(s));
                }
                p.advance(n);offset+=n;
            }
            assert(peak>200 && peak<30000 && offset==tone.size()+480);
        }
        auto a=synth(Cue::Move),b=synth(Cue::Select);
        CuePlayer p;p.start(a);p.advance(333);p.start(b);
        int16_t block[480];p.render(block,40);assert(block[0]==a[333]);
        p.advance(40);p.render(block,180);assert(block[208]==b[144]);
        for(int level:{0,5,75,100}){
            CuePlayer q;
            for(int i=0;i<40;i++){
                q.start(i%2?a:b,level*9/10);
                q.render(block,240);
                for(int sample:block)assert(level?std::abs(sample)<27000:sample==0);
                q.advance(157);
            }
        }
        for(int level:{75,100}) {
            CuePlayer fast;
            fast.start(b,level);fast.advance(465);
            for(int i=0;i<80;i++) {
                int16_t next[2];fast.render(next,1);
                fast.start(i%2?a:b,level);
                fast.render(block,31);
                assert(block[0]==next[0] && block[1]==next[1]);
                fast.advance(31);
            }
        }
        puts("PASS five stereo tones, startup silence, 67-frame partial writes, retry and 3ms crossfade");
        for(int volume:{0,75,100})for(int id=1;id<=5;id++) {
            auto tone=synth(static_cast<Cue>(id));
            int gain=volume*9/10;
            for(size_t offset=1;offset+192<tone.size();offset+=71) {
                CuePlayer q;
                q.start(tone,gain);q.advance(offset);
                CuePlayer::Tail tail;
                assert(q.stopTail(tail)==(gain!=0));
                if(gain) {
                    assert(tail[0]==tone[offset]*gain/100);
                    assert(tail[tail.size()-2]==0 && tail.back()==0);
                }
                q.prime();
                int16_t whole[2*672],partial[2*672];
                q.render(whole,672);
                for(int i=0;i<=480;i++)assert(!whole[2*i] && !whole[2*i+1]);
                assert(whole[2*(480+144)]==tone[offset+144]*gain/100);
                for(int i=0;i<672;) {
                    int n=std::min(37,672-i);
                    q.render(partial+2*i,n);q.advance(n);i+=n;
                }
                assert(!memcmp(whole,partial,sizeof whole));
            }
        }
        puts("PASS menu underrun fade-in, short writes and pause exit ramp at 0, 75 and 100 percent");
    }

    vector<Item> games={{"Demo.3dsx","Peel Demo","SD 1  /  Demo.3dsx"},
                        {"Other.3dsx","Other","SD 2  /  Demo.3dsx"}};
    // Directories stand in for files whose first read raises an I/O error.
    {
        fs::path conf="data/peel/settings.conf",state="data/peel/library.conf";
        auto game=peel::profile(games[0].source);
        for(auto f:{conf,state,game}){
            if(fs::exists(f))fs::rename(f,f.string()+".good");
            fs::create_directory(f);
        }
        Catalog broken(games);
        auto& p=broken.prefs;
        assert(!broken.historyReadable && !p.globalReadable && !p.gameReadable);
        assert(!broken.saveHistory({{"fav.demo","1"}}));
        for(bool local:{false,true}){
            p.local=local;p.row=0;p.change(1);assert(p.failed);
        }
        // Fallback values must never become the known-good checkpoint.
        auto good=SessionTools::checkpoint(p);
        auto bytes=[&]{std::ifstream in(good,std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};
        const bool hadGood=fs::exists(good);
        const auto before=bytes();
        assert(!SessionTools::remember(p) && fs::exists(good)==hadGood && bytes()==before);
        // The same holds for the shared graphics file.
        auto& shared=p.shared;
        const auto dir=shared.saveDir.empty()?fs::path("data/peel/save"):shared.saveDir;
        const auto picks=shared.picks;
        const bool hadFile=fs::exists(dir/"peel-gles.cfg");
        if(hadFile)fs::rename(dir/"peel-gles.cfg",dir/"peel-gles.cfg.kept");
        fs::create_directories(dir/"peel-gles.cfg");
        shared.load(dir,0);
        assert(!shared.readable && !shared.change(0,!shared.picks[0],0) && fs::is_directory(dir/"peel-gles.cfg"));
        fs::remove(dir/"peel-gles.cfg");
        if(hadFile)fs::rename(dir/"peel-gles.cfg.kept",dir/"peel-gles.cfg");
        shared.load(dir,0);
        assert(shared.readable && shared.picks==picks);
        // A regular file that failed to read can still be replaced. Only the flag protects it.
        {std::ofstream(dir/"peel-gles.cfg")<<"v1 0 0 3 0 1 1\n";}
        shared.load(dir,0);
        shared.readable=false;
        assert(!shared.change(0,1,0));
        {std::ifstream in(dir/"peel-gles.cfg");std::string line;std::getline(in,line);assert(line=="v1 0 0 3 0 1 1");}
        int strays=0;
        for(auto& e:fs::directory_iterator(dir))strays+=e.path().filename().string().rfind("peel-gles.cfg.",0)==0;
        assert(!strays);
        fs::remove(dir/"peel-gles.cfg");
        shared.load(dir,0);
        assert(shared.readable && shared.picks==picks);
        for(auto f:{conf,state,game}){
            assert(fs::is_directory(f));fs::remove(f);
            if(fs::exists(f.string()+".good"))fs::rename(f.string()+".good",f);
        }
        puts("PASS unreadable settings, history and graphics file allow startup without overwriting data or the known-good checkpoint");
    }
    Catalog m(games);
    {
        for(int side:{17,21,34,40,118,189}) {
            std::vector<uint32_t> pixels((side+2)*(side+2));
            std::vector<uint64_t> hashes;
            for(int i=0;i<MARK_COUNT;i++) {
                std::fill(pixels.begin(),pixels.end(),0u);
                peel_mark(pixels.data()+side+3,side+2,side,i,0xffffff);
                uint64_t hash=0;
                for(int y=0;y<side+2;y++)for(int x=0;x<side+2;x++) {
                    auto c=pixels[y*(side+2)+x];
                    if(x==0 || y==0 || x==side+1 || y==side+1)assert(!c);
                    hash=hash*131+c;
                }
                assert(hash && std::find(hashes.begin(),hashes.end(),hash)==hashes.end());
                hashes.push_back(hash);
            }
        }
        for(int i=0;i<peel::sections[5];i++) {
            assert(peel_setting_marks[i]<MARK_COUNT);
            for(int j=0;j<i;j++)assert(peel_setting_marks[i]!=peel_setting_marks[j]);
        }
        assert(peel_setting_marks[peel::stickRow+2]==MARK_MIC && peel_setting_marks[peel::graphicsRow-1]==MARK_TILT);
        puts("PASS distinct menu symbols and bounded strokes at six sizes");
    }
    {
        auto width=[](const char *s,void*){return int(rnds::utf8to32(s).size());};
        char lines[3][HELP_BYTES];
        assert(help_wrap("One. Two.",10,lines,3,width,nullptr)==1);
        assert(help_wrap("One two three four",16,lines,3,width,nullptr)==2);
        assert(string(lines[0])=="One two" && string(lines[1])=="three four");
        assert(help_wrap("셰이더 캐시 한도를 설정합니다.",13,lines,3,width,nullptr)==2);
        assert(string(lines[0])+" "+lines[1]=="셰이더 캐시 한도를 설정합니다.");
        assert(help_wrap("F + R2 toggles speed",13,lines,3,width,nullptr)==2);
        assert(string(lines[0])=="F + R2");
        assert(help_wrap("저장 위치는 SD 카드입니다.",11,lines,3,width,nullptr)==2);
        assert(string(lines[1])=="SD 카드입니다.");
        assert(help_wrap("Up to 30 FPS",8,lines,3,width,nullptr)==2);
        assert(string(lines[1])=="30 FPS");
        assert(help_wrap("가나다라마바사",3,lines,3,width,nullptr)==3);
        assert(string(lines[0])=="가나다" && string(lines[2])=="사");
        assert(help_wrap("测试内容，测试。",4,lines,3,width,nullptr)==3);
        assert(string(lines[1]).find("，")!=0);
        assert(help_wrap("first\nsecond",20,lines,3,width,nullptr)==2);
        puts("PASS balanced help, Korean, English, shortcuts, CJK punctuation and long tokens");
    }
    assert(!m.cardOpen);
    {
        Catalog cfg(games);
        cfg.key(Key::X);
        auto& p=cfg.prefs;
        auto& g=p.shared;
        g.load("data/peel/save",0x0004000000ABC000ULL);
        fs::path profiles=fs::path(g.root)/"peel";
        cfg.changePage(5);
        cfg.key(Key::Y);assert(cfg.mods.active && cfg.mods.names.size()==2);
        cfg.key(Key::B);assert(cfg.hub && !fs::exists(profiles));
        for(auto name:{"B","C","D","E","F","G","H","I","J"})fs::create_directories(profiles/name/"romfs");
        fs::create_directories(profiles/"A");
        std::ofstream(profiles/"A"/"code.bps")<<"BPS1";
        std::ofstream(profiles/"A"/"exheader.bin")<<"test";
        cfg.tap(533,258);
        assert(cfg.mods.active && cfg.mods.names.size()==12 && cfg.mods.cursor==1);
        cfg.key(Key::DOWN);
        assert(cfg.mods.header && cfg.mods.code && !cfg.mods.rom);
        cfg.key(Key::R);assert(cfg.mods.cursor==5 && cfg.mods.rom);
        cfg.tap(555,36);assert(cfg.mods.cursor==10);
        // Losing the title while returning from a long plugin list must not
        // replace the list underneath its current cursor.
        auto root=g.root;g.root=(profiles/"A"/"code.bps").string()+"/";cfg.mods.plugin=true;
        cfg.modKey(Key::X);
        assert(cfg.mods.active && cfg.mods.failed && cfg.mods.plugin && cfg.mods.names.at(cfg.mods.cursor)=="I");
        g.root=root;cfg.mods.plugin=false;
        cfg.key(Key::RIGHT);assert(cfg.mods.cursor==0);
        cfg.tap(52,234);assert(cfg.mods.cursor==2);
        cfg.tap(52,450);assert(!cfg.mods.active && !fs::exists(profiles/".active"));
        cfg.key(Key::L);p.row=peel::modRow;
        cfg.tap(300,442);assert(cfg.mods.active);
        cfg.tap(58,235);
        Feedback saved(cfg);
        cfg.tap(542,442);assert(saved.after(cfg)==peel::Cue::Saved && !cfg.mods.active);
        assert(g.profile=="A" && peel::graphics::Read(g.root)=="A");
        cfg.key(Key::SELECT);cfg.key(Key::DOWN);
        fs::remove(profiles/"B"/"romfs");
        cfg.key(Key::A);assert(cfg.mods.failed && cfg.mods.active && peel::graphics::Read(g.root)=="A");
        cfg.key(Key::B);cfg.key(Key::X);assert(peel::graphics::Read(g.root)==".off");
        assert(fs::exists(profiles/"A"/"code.bps"));
        for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int width:{640,1024}) {
            auto words=language(tag);
            View v(width,width*3/4,words.lang);
            v.light=width==1024;
            auto shot=[&](string name){
                v.settings(words,games[0],p,false,&cfg);
                if(name=="fit" || name=="resolution" || words.lang==peel::KO || words.lang==peel::EN)for(int i:{0,1}) {
                    auto file=name+"-"+tag+"-"+std::to_string(width)+"-"+std::to_string(i)+".rgb";
                    std::ofstream out(file,std::ios::binary);
                    out.write(reinterpret_cast<char*>(v.panels[i].data()),v.w*v.h*4);
                }
            };
            cfg.changePage(DISPLAY_COMMON);p.row=peel::modRow;cfg.key(Key::SELECT);cfg.key(Key::DOWN);
            shot("profiles");cfg.key(Key::B);
            assert(!v.tabSlide.initialized);
            p.row=peel::graphicsRow;
            shot("shader");assert(!v.nextTick);
            p.row=peel::halfRow;shot("targets");
            cfg.changePage(DISPLAY_MANAGE);shot("manage");
            assert(v.tabSlide.toX==538 && v.nextTick);
            assert(v.panels[1][v.px(59)*v.w+v.px(558)]==v.ui(gold));
            assert(v.panels[1][v.px(59)*v.w+v.px(198)]==v.ui(ink));
            auto start=v.tabSlide.start;
            banana::Damage dirty[2]{};
            v.animate(start+60,dirty);
            assert(dirty[0].empty() && !dirty[1].empty() && v.nextTick);
            cfg.key(Key::L);p.row=peel::graphicsRow+2;
            shot("lower");
            assert(v.tabSlide.toX==178 && v.motion.toY==v.motion.fromY);
            v.animate(v.tabSlide.start+150,dirty);
            assert(!v.nextTick && v.tabSlide.fromX==178);
            cfg.changePage(0);p.row=1;shot("fit");
            if(words.lang==peel::CN || words.lang==peel::TW) {
                checkChineseSpacing(v,v.graphicsGoal(1,words.lang),19);
                checkChineseSpacing(v,peel::options[1].name.get(words.lang),PEEL_HEADING);
                checkChineseSpacing(v,peel::options[1].choices[0].title.get(words.lang),31);
            }
            p.row=0;shot("resolution");
            for(int r=0;r<DISPLAY_END;r++)
                for(size_t j=0;j<peel::options[r].choices.size();j++)v.graphicDiagram(r,int(j));
        }
        puts("PASS Simplified and Traditional Chinese glyph spacing at 640 and 1024");
        puts("PASS profile pagination, cancel, apply, stale folder and safe disable");
        for(auto lang:{peel::EN,peel::KO,peel::CN,peel::TW})for(int w:{640,1024}) {
            View v(w,w*3/4,lang);
            for(auto text:{"Hello","안녕","やあ","Olá","Привет","你好","A","가","简","R2","KOR","OpenGL","1%"}) {
                std::fill(v.panels[0].begin(),v.panels[0].end(),0u);
                v.inkText(text,100,100,126,70,31,0xffffff);
                int x0=w,x1=0,y0=w,y1=0;
                for(int y=0;y<w*3/4;y++)for(int x=0;x<w;x++)if((v.panels[0][y*w+x]&255)>=64) {
                    x0=std::min(x0,x);x1=std::max(x1,x+1);y0=std::min(y0,y);y1=std::max(y1,y+1);
                }
                assert(x0<x1 && std::abs(x0+x1-2*v.px(100)-v.px(126))<=1 && std::abs(y0+y1-2*v.px(100)-v.px(70))<=1);
            }
        }
        for(auto lang:{peel::EN,peel::KO,peel::CN,peel::TW})for(int w:{640,1024}) {
            View v(w,w*3/4,lang);
            auto ink=[&](const char* text) {
                std::fill(v.panels[1].begin(),v.panels[1].end(),0u);
                v.lineText(1,text,100,100,49,19,0xffffff,60,1);
                int y0=w,y1=0;
                for(int y=0;y<w*3/4;y++)for(int x=0;x<w;x++)if((v.panels[1][y*w+x]&255)>=64)y0=std::min(y0,y),y1=std::max(y1,y+1);
                return std::pair<int,int>(y0,y1);
            };
            auto H=ink("H");
            assert(std::abs(H.first+H.second-2*v.px(100)-v.px(49))<=2);
            for(auto text:{"z","x","q","p","y","g","r","i","1","Shift"}) {
                auto at=ink(text);
                bool tail=strchr("qpyg",*text);
                assert(tail?at.second>H.second+1:std::abs(at.second-H.second)<=1);
            }
        }
        puts("PASS letters in the setting pictures are centered by their ink");
        puts("PASS keys share one baseline in the middle of the key");
        puts("PASS graphics diagrams, Manage shortcut and reversible tab slide at both panel sizes");
    }
    for(auto tag:{"ko","en","zh-cn","zh-hant"}) for(int w:{640,1024}) {
        auto words=language(tag);
        View v(w,w*3/4,words.lang);
        rnds::TextStyle style{v.font,float(v.px(18))};
        for(int i=peel::graphicsRow;i<=peel::modRow;i++) {
            const auto& opt=peel::options[i];
            auto row=card_graphics_text(i-peel::graphicsRow,words.lang);
            assert(row.label && !strcmp(row.label,opt.name.get(words.lang)));
            assert(row.help && !strcmp(row.help,opt.help.get(words.lang)));
            char lines[3][HELP_BYTES];
            int n=help_wrap(row.help,v.px(514),lines,3,[](const char* text,void* ctx) {
                auto& st=*static_cast<rnds::TextStyle*>(ctx);
                return int(std::ceil(rnds::layoutLine(rnds::utf8to32(text),st).width));
            },&style);
            assert(n>0 && !strstr(lines[n-1],"…"));
        }
    }
    puts("PASS shared graphics help fits the library in all four languages");
    {
        peel::Preferences p;
        p.open("Fallback test");
        auto row=[](const char* key){
            for(size_t i=0;i<peel::options.size();++i) if(peel::options[i].key==key) return int(i);
            abort();
        };
        int fps=row("peel_fps"), res=row("peel_resolution");
        p.system.clear();
        p.global={{"peel_fps","temp"},{"peel_resolution","2"}};
        p.game={{"peel_fps","bogus"},{"peel_resolution","9"}};
        assert(p.index(fps,true)==2 && p.index(res,true)==5);
        p.global["peel_fps"]="bogus";
        assert(p.index(fps,true)==peel::options[fps].initial);
        p.system={{"peel_fps","detail"}};
        assert(p.index(fps,true)==3);
        puts("PASS an unknown value falls through to the layer below");
    }
    {
        namespace fs=std::filesystem;
        peel::Preferences p;
        p.open("Locale test");
        p.system.clear();
        p.global={{"peel_language","Spanish"},{"peel_region","Europe"}};
        p.row=peel::languageRow;
        assert(p.launchLocale(peel::EN)=="Next launch   ·   Español   /   Europe");
        p.toggleScope();
        p.change(1);
        assert(!p.failed && p.customLocale(p.row) && p.value(p.row,peel::EN)=="Nederlands");
        p.change(0);
        assert(!p.failed && !p.customLocale(p.row) && p.value(p.row,peel::EN)=="Español");
        p.game={{"peel_language","English"},{"peel_region","Auto"}};
        p.toggleScope();
        assert(p.value(p.row,peel::EN)=="Español" && p.launchLocale(peel::EN)=="Next launch   ·   English   /   Auto");
        auto& g=p.shared;
        g.load("data/peel/save",0x0004000000123400ULL);
        fs::path dir=fs::path(g.root)/"peel"/"Sample";
        fs::create_directories(dir);
        std::ofstream(dir/"code.bps")<<"BPS1";
        std::ofstream(dir/"exheader.bin")<<"Header";
        assert(g.change(g.mods,0,1) && g.profile=="Sample" && g.profileHeader && !g.legacyHeader);
        for(auto tag:{"ko","en","zh-cn","zh-hant"}) for(int w:{640,1024}) {
            auto words=language(tag);
            View v(w,w*3/4,words.lang);
            auto capture=[&](const string& name) {
                v.settings(words,games[0],p,false);
                if(w==640) for(int i:{0,1}) {
                    std::ofstream f(name+"-"+tag+std::to_string(i)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[i].data()),640*480*4);
                }
            };
            p.row=peel::languageRow;
            capture("lang");
            p.row=peel::modRow;
            capture("mods");
            assert(strstr(p.modHelp(words.lang),"exheader.bin"));
        }
        p.change(0);
        assert(!p.failed && g.profile==".off" && !g.profileHeader && fs::exists(dir/"exheader.bin"));
        std::ofstream(fs::path(g.root)/"exheader.bin")<<"Header";
        p.change(-1);
        assert(!p.failed && g.profile==".default" && g.legacyHeader && !g.profileHeader);
        assert(strstr(p.modHelp(peel::EN),"Legacy"));
        fs::remove(dir/"exheader.bin");
        fs::create_symlink(fs::absolute(fs::path(g.root)/"exheader.bin"),dir/"exheader.bin");
        p.change(0);p.change(1);
        assert(g.profile=="Sample" && !g.profileHeader);
        std::ofstream(dir/"code.ips")<<"PATCH";
        assert(!peel::graphics::Valid(dir));
        puts("PASS console locale source, reset and profile header hints, Off, Legacy and conflicting patches");
    }
    {
        Catalog guide(games);
        guide.welcome=true;
        guide.key(Key::LEFT);assert(guide.guidePage==2);
        guide.tap(576,422);assert(guide.guidePage==0);
        guide.tap(256,90);assert(guide.guidePage==1);
        guide.tap(218,90);assert(guide.guidePage==1);
        guide.tap(48,420);assert(guide.guidePage==0);
        for(auto lang:{"en","ko","zh-cn","zh-hant"})for(int w:{640,1024}) {
            auto words=language(lang);
            View v(w,w*3/4,words.lang);
            v.light=w==1024;
            for(int i=0;i<3;++i) {
                int64_t time=1000+i*200;
                assert(guide.guidePage==i && !guide.launch);
                v.render(words,guide);
                v.changeScene(View::sceneFor(guide),time);
                banana::Damage area{};
                auto frame=v.lowerFrame(time,area);
                if(i==0)assert(frame==v.panels[1].data() && v.slidePixels.empty());
                else {
                    assert(frame!=v.panels[1].data() && !area.empty() && v.nextTick==time+17);
                    assert(frame[v.px(80)*w+v.px(22)+v.px(12)]==v.panels[1][v.px(80)*w+v.px(22)]);
                    assert(v.lowerFrame(time+140,area)==v.panels[1].data());
                }
                if(w==640 || words.lang==peel::KO){
                    std::ofstream f("guide-"+string(lang)+std::to_string(w)+"-"+std::to_string(i)+".rgb",std::ios::binary);
                    for(auto& panel:v.panels)f.write((char*)panel.data(),w*v.h*4);
                }
                guide.key(Key::R);
            }
            banana::Damage area{};
            v.changeScene(View::sceneFor(guide),2000);
            assert(v.direction<0);
            v.changeScene(View::sceneFor(guide),2001);
            assert(!v.direction && v.lowerFrame(2002,area)==v.panels[1].data());
            assert(v.titleBlock("Sample",220,540,23)==1);
            assert(v.titleBlock("별빛 정원과 종이별 이야기 • A very long library title with multiple words 天空冒險物語",220,540,23)==2);
            assert(v.titleBlock(string(120,'W'),220,540,23)==2);
        }
        guide.tap(303,423);
        assert(!guide.welcome && !guide.launch && guide.history.count("welcome.015"));
        puts("PASS three guide pages, touch, navigation, slide reversal and long titles at both sizes");
    }
    {
        Catalog ui(games);
        ui.welcome=true;
        ui.key(Key::A);
        assert(!ui.welcome && !ui.launch);
        ui.key(Key::X); ui.key(Key::START);
        assert(ui.cardOpen && ui.lab.open && ui.lab.page==3);
        ui.key(Key::B); ui.key(Key::B);
        ui.updates.message("available v0.1.6 123 test");
        ui.tap(520,448);
        assert(ui.updates.open && !ui.launch);
        ui.key(Key::B);
        ui.slots.latest=4;
        ui.slots.item[4].bytes=1;
        ui.key(Key::START);
        assert(!ui.launch && ui.resume==4);
        ui.key(Key::RIGHT); ui.key(Key::A);
        assert(ui.resume==0 && !ui.launch);
        ui.key(Key::B);
        assert(ui.resume<0);
        ui.tap(177,372);ui.tap(384,372);
        assert(ui.resume<0 && !ui.launch && !ui.editing);
        ui.key(Key::MENU);assert(ui.cardOpen);
        ui.tap(282,415);assert(ui.resume==4 && !ui.launch);
        ui.key(Key::B);assert(ui.cardOpen && ui.resume<0);
        ui.tap(76,415);assert(!ui.cardOpen && !ui.editing);
        ui.tap(282,372);
        assert(ui.resume==4);
        ui.tap(447,427);
        assert(ui.launch && ui.resume==4);
        Catalog play(games);
        play.slots.latest=4;play.slots.item[4].bytes=1;
        play.tap(495,372);
        assert(play.launch && play.resume<0);
        puts("PASS Play stays on the right and manual slots in the middle in the library and play card");
    }
    {
        Catalog menu(games);
        menu.key(Key::X); menu.key(Key::R); menu.key(Key::R); menu.key(Key::R);
        assert(menu.editing && menu.prefs.section()==2);
        menu.key(Key::START);
        auto& u=menu.updates;
        // Beta: test.sh and earlier blocks leave last.log, library.conf and settings.conf, which
        // mark an existing install. The fresh-install default is tested in the channel block.
        assert(fs::exists("data/peel/last.log") && u.open && u.startup && u.previews);
        menu.key(Key::DOWN); menu.key(Key::A);
        assert(!u.startup && !Updates{}.startup);
        menu.key(Key::A);
        u.current="v0.1.4-dev"; u.previous="v0.1.3";
        u.message("available v0.1.4 36305235 testdigest");
        menu.tap(215,285); assert(u.confirm && u.row==3 && u.worker<0);
        menu.key(Key::B); assert(!u.confirm && u.open);
        menu.tap(215,345); assert(u.confirm && u.row==4);
        menu.key(Key::UP); assert(!u.confirm && u.row==3);
        for (auto lang:{"ko","en","zh-cn","zh-hant"}) {
            auto words=language(lang);
            for (int w:{640,1024}) {
                View v(w,w*3/4,words.lang);
                v.software(words,u);
                if (w==640) for (int i=0;i<2;++i) {
                    std::ofstream f("update-"+string(lang)+std::to_string(i)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[i].data()),640*480*4);
                }
            }
        }
        menu.key(Key::B); assert(!u.open && menu.editing);
        menu.tap(310,440); assert(u.open);
        u.message("progress 43"); menu.key(Key::B);
        assert(u.open && u.busy() && u.percent==43);
        u.message("error invalid"); assert(!u.busy() && u.error=="invalid");
        menu.tap(96,428); assert(!u.open);
        puts("PASS Update settings, confirmation, cancel, toggle, touch and progress lock");
    }
    {
        // Update channel: new installs start on Stable, existing installs keep what they had.
        int n=0;
        auto root=[&](){ auto r=fs::path("channel")/std::to_string(++n)/"peel"; fs::create_directories(r); return r; };
        auto text=[](const fs::path& f){ std::ifstream in(f); return string(std::istreambuf_iterator<char>(in),{}); };
        // Fresh card: only what the tile creates on every launch.
        auto fresh=root();
        std::ofstream(fresh/"standalone.log")<<"log\n";
        {
            Updates u(fresh/"updates.conf");
            assert(!u.previews && u.startup && u.readable);
            auto saved=peel::read(fresh/"updates.conf");
            assert(saved.at("channel")=="stable" && saved.at("prereleases")=="off" && saved.at("check_on_start")=="on");
            assert(!Updates(fresh/"updates.conf").previews);
        }
        // Fail the real atomic write, even as root, without affecting the other tests.
        // The child can create an empty marker but cannot write any config bytes.
        {
            auto r=root();
            const auto conf=r/"updates.conf";
            const auto child=fork();
            assert(child>=0);
            if (!child) {
                struct rlimit limit{0,0};
                signal(SIGXFSZ,SIG_IGN);
                assert(setrlimit(RLIMIT_FSIZE,&limit)==0);
                Updates u(conf);
                assert(!u.previews && u.state==Updates::Error && u.error=="storage");
                assert(!fs::exists(conf) && fs::is_regular_file(u.pendingStable()));
                _exit(0);
            }
            int status=0;
            assert(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==0);
            std::ofstream(r/"library.conf")<<"welcome.015 = 1\n";
            Updates again(conf);
            assert(!again.previews && again.startup && again.state==Updates::Idle);
            assert(!fs::exists(again.pendingStable()));
            auto saved=peel::read(conf);
            assert(saved.at("channel")=="stable" && saved.at("prereleases")=="off");
            // A real user preference always wins over a leftover marker.
            again.markStable();
            peel::save(conf,{{"prereleases","on"},{"check_on_start","off"}});
            Updates beta(conf);
            assert(beta.previews && !beta.startup && !fs::exists(beta.pendingStable()));
        }
        // Any trace of an earlier run without updates.conf keeps today's default, Beta.
        for (auto trace:{"updates/","library.conf","settings.conf","games/","names.conf","last.log","last.1.log",
                         "save/","states/","vault/","installed/","stick.conf","keyboard-language.cfg","learning-v1.bin","guard.log","diagnostics/","cheats/","amiibo/",
                         "camera/","core-options.cfg","background.png"}) {
            auto r=root();
            string name=trace;
            if (name.back()=='/') fs::create_directories(r/name);
            else std::ofstream(r/name)<<"x\n";
            Updates u(r/"updates.conf");
            assert(u.previews && u.startup);
            auto saved=peel::read(r/"updates.conf");
            assert(saved.at("channel")=="beta" && saved.at("prereleases")=="on");
        }
        // Files written by v0.1.4 .. v0.2.10 keep their choice, and the start setting.
        for (auto [pre,beta]:std::initializer_list<std::pair<const char*,bool>>{{"on",true},{"off",false}}) {
            auto r=root();
            peel::save(r/"updates.conf",{{"check_on_start","off"},{"prereleases",pre},{"future","kept"}});
            Updates u(r/"updates.conf");
            assert(u.previews==beta && !u.startup);
            auto saved=peel::read(r/"updates.conf");
            assert(saved.at("channel")==(beta?"beta":"stable") && saved.at("prereleases")==pre);
            assert(saved.at("check_on_start")=="off" && saved.at("future")=="kept");
        }
        // An existing file without the key, or an empty one, is an existing install: Beta.
        for (auto content:{"check_on_start = on\n",""}) {
            auto r=root();
            std::ofstream(r/"updates.conf")<<content;
            assert(Updates(r/"updates.conf").previews);
            assert(peel::read(r/"updates.conf").at("prereleases")=="on");
        }
        // A rollback to an older version rewrites only the two old keys. prereleases decides.
        {
            auto r=root();
            peel::save(r/"updates.conf",{{"check_on_start","on"},{"prereleases","off"},{"channel","beta"}});
            Updates u(r/"updates.conf");
            assert(!u.previews && peel::read(r/"updates.conf").at("channel")=="stable");
        }
        // Toggling the channel or the start check changes only that setting.
        {
            auto r=root();
            std::ofstream(r/"library.conf")<<"welcome.015 = 1\n";
            Updates u(r/"updates.conf");
            assert(u.previews && u.startup);
            u.open=true; u.row=1; u.key(Key::A);
            assert(!u.startup && u.previews && u.state!=Updates::Error);
            assert(peel::read(r/"updates.conf").at("prereleases")=="on");
            u.row=1; u.key(Key::A);
            assert(u.startup && peel::read(r/"updates.conf").at("check_on_start")=="on");
        }
        // updates.conf that cannot be read: today's fallback, nothing written over it, and a
        // change reports the storage error without changing the setting shown.
        {
            auto r=root();
            fs::create_directories(r/"updates.conf");
            Updates u(r/"updates.conf");
            assert(!u.readable && u.previews && !u.startup && fs::is_directory(r/"updates.conf"));
            u.open=true; u.row=2; u.key(Key::A);
            assert(u.previews && u.state==Updates::Error && u.error=="storage" && u.worker<0);
            u.row=1; u.state=Updates::Idle; u.key(Key::RIGHT);
            assert(!u.startup && u.state==Updates::Error && u.error=="storage");
        }
        // updates.conf becomes unusable after a successful start (replaced by a folder, so the
        // write cannot happen): the setting shown does not change. CI runs as root, so a
        // read-only folder cannot force a failed save itself.
        {
            auto r=root();
            peel::save(r/"updates.conf",{{"check_on_start","on"},{"prereleases","on"},{"channel","beta"}});
            Updates u(r/"updates.conf");
            auto before=text(r/"updates.conf");
            fs::remove(r/"updates.conf");
            fs::create_directories(r/"updates.conf"/"blocked");
            u.open=true; u.row=2; u.key(Key::LEFT);
            assert(u.previews && u.state==Updates::Error && u.error=="storage");
            fs::remove_all(r/"updates.conf");
            std::ofstream(r/"updates.conf")<<before;
            assert(Updates(r/"updates.conf").previews);
        }
        // Check results: a channel without a release and a newer installed version are not errors.
        {
            auto r=root();
            std::ofstream(r/"library.conf")<<"x = 1\n";
            Updates u(r/"updates.conf");
            u.message("current - none");
            assert(u.state==Updates::Latest && u.reason=="none" && u.latest.empty());
            u.message("error unavailable");
            assert(u.state==Updates::Error && u.error=="unavailable");
            for (string why:{"unsigned","signature","crypto"}) {
                u.message("error "+why);
                assert(u.state==Updates::Error && u.error==why && !u.confirm && !u.busy());
            }
            // A backup is told apart by what its updater does, not by its version number.
            fs::create_directories(r/"backup");
            assert(!Updates::verifies(r/"backup"));
            std::ofstream(r/"backup/update.py")<<"MANIFEST = 1\n";
            assert(!Updates::verifies(r/"backup"));
            std::ofstream(r/"backup/update.py")<<"peel3ds-release-v1\n";
            assert(Updates::verifies(r/"backup"));
            // A restore that was cut short leaves the only backup in retired. The first frame brings it
            // back, and its version and signature support must then be read together.
            const fs::path work="data/peel/updates";  // The sandbox copy of /data.
            assert(!fs::exists(work));
            for (bool signs:{true,false}) {
                fs::create_directories(work/"retired/runtime");
                std::ofstream(work/"retired/library")<<"x";
                std::ofstream(work/"retired/runtime/peel-runtime.json")<<"{\n  \"release\": \"v0.2.11\"\n}\n";
                std::ofstream(work/"retired/update.py")<<(signs?"peel3ds-release-v1\n":"MANIFEST = 1\n");
                Updates early(r/"updates.conf");
                assert(early.previous.empty() && !early.previousVerifies);
                peel::finishUpdate(work,false);
                early.loadBackup();
                assert(early.previous=="v0.2.11" && early.previousVerifies==signs);
                Updates later(r/"updates.conf");
                assert(later.previous=="v0.2.11" && later.previousVerifies==signs);
                fs::remove_all(work);
            }
            u.message("current v0.2.11 older");
            assert(u.state==Updates::Latest && u.reason=="older" && u.latest=="v0.2.11");
            u.message("current v0.2.11");
            assert(u.state==Updates::Latest && u.reason.empty());
            u.message("available v0.2.12 100 abc");
            assert(u.state==Updates::Available && u.latest=="v0.2.12");
        }
        // Every channel string fits its place in all four languages at both widths, and each
        // state is drawn at both sizes for a look at alignment.
        namespace C=channel_text;
        Updates u(fresh/"updates.conf");
        u.current="v0.2.10"; u.previous="v0.2.9"; u.open=true;
        struct Shot { const char* name; bool beta; int row; const char* line; };
        const Shot shots[]={{"stable-none",false,0,"current - none"},{"stable-older",false,0,"current v0.2.9 older"},
                            {"missing-zip",false,0,"error unavailable"},
                            {"unsigned",true,3,"error unsigned"},{"bad-signature",true,3,"error signature"},
                            {"no-crypto",false,3,"error crypto"},{"restore-unsigned",true,4,"current v0.2.10 same"},
                            {"row-stable",false,2,"current - none"},{"row-beta",true,2,"current v0.2.10 same"},
                            {"beta-available",true,3,"available v0.2.11 33533224 abc"}};
        for (auto lang:{"en","ko","zh-cn","zh-hant"}) for (int width:{640,1024}) {
            auto words=language(lang);
            View v(width,width*3/4,words.lang);
            auto fits=[&](peel::Text s,int size,int w) {
                int fit=size;
                string str=s.get(words.lang);
                if (v.fitLine(str,fit,w,false).width>v.px(w)) {
                    fprintf(stderr,"too wide %s %d: %s\n",lang,width,str.c_str());
                    assert(false);
                }
            };
            fits(C::row,19,343); fits(C::stable,17,172); fits(C::beta,17,172);
            fits(C::aboutStable,17,606); fits(C::aboutBeta,17,606);
            fits(C::noStable,27,562); fits(C::noNewerStable,27,562);
            fits(C::unavailable,27,562); fits(C::retry,17,606);
            for (auto& s:{C::unsignedZip,C::badSignature,C::noCrypto}) fits(s,27,562);
            for (auto& s:{C::unsignedNote,C::badSignatureNote,C::noCryptoNote,C::oldBackup}) fits(s,17,606);
            fits(C::noStableNote,17,606); fits(C::keepNote,17,606);
            fits(C::latestStable,17,265); fits(C::latestBeta,17,265);
            for (auto& s:shots) {
                u.previews=s.beta; u.row=s.row; u.confirm=false;
                u.message(s.line);
                u.confirm=s.row==4;
                v.software(words,u);
                for (int i=0;i<2;++i) {
                    std::ofstream f("channel-"+string(s.name)+"-"+lang+"-"+std::to_string(width)+"-"+std::to_string(i)+".rgb",
                                    std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[i].data()),std::streamsize(v.w)*v.h*4);
                }
            }
        }
        puts("PASS Update channel: new and existing installs, old settings, rollback, save failure, results and layout");
    }
    {
        Catalog first(games);
        auto& u=first.updates;
        // Exercise the preview-to-release transition, even when the notes share a tag.
        u.current="v0.3.6-dev";
        u.localNotes=ReleaseNotes::installed(u.current);
        std::ifstream notesFile("runtime/whats-new.tsv");
        std::string row;
        assert(std::getline(notesFile,row) && row=="v0.3.6");
        size_t noteCount=0;
        while(std::getline(notesFile,row)) if(!row.empty()) ++noteCount;
        assert(noteCount>0 && u.localNotes.items.size()==noteCount && !ReleaseNotes::installed("v0.3.7").items.size());
        assert(!ReleaseNotes::parse("v0.3.6\nnew\tshort","v0.3.6").items.size());
        first.welcome=true;
        first.showNewVersion();
        assert(!u.reading());
        first.key(Key::A);
        assert(u.reading() && !first.launch && !u.open);
        first.key(Key::DOWN);
        assert(u.notes().selected==(noteCount>1 ? 1 : 0));
        first.tap(70,90);
        assert(u.notes().selected==0);
        first.tap(584,440);
        assert(!u.reading() && !first.launch && !first.back);
        Catalog again(games);
        auto& a=again.updates;
        a.current=u.current; a.localNotes=ReleaseNotes::installed(a.current);
        again.showNewVersion(); assert(!a.reading());
        a.current="v0.3.6"; again.showNewVersion();
        assert(a.reading());
        again.key(Key::B); assert(!a.reading() && !again.back);
        again.key(Key::X); again.key(Key::L); again.key(Key::L); again.key(Key::START);
        assert(a.open);
        again.tap(208,436);
        assert(a.notesPage==Updates::Installed && a.notes().selected==0);
        for (auto lang:{"ko","en","zh-cn","zh-hant"}) for(int w:{640,1024}) {
            auto words=language(lang);
            View v(w,w*3/4,words.lang);
            for(int j=0;j<int(a.notes().items.size());j++) {
                assert(a.notes().selected==j);
                v.whatsNew(words,a);
                if(w==640) {
                    for(int p=0;p<2;p++) {
                        std::ofstream out("notes-"+string(lang)+std::to_string(j)+"-"+std::to_string(p)+".rgb",std::ios::binary);
                        out.write(reinterpret_cast<char*>(v.panels[p].data()),w*w*3);
                    }
                }
                again.key(Key::DOWN);
            }
        }
        again.key(Key::A); assert(!a.reading() && a.open && !a.confirm);
        a.message("available v0.3.6 123 digest");
        auto waitForNotes=[&] {
            assert(a.fetchingNotes && a.fd>=0);
            while (a.fd>=0) {
                pollfd ev{a.fd,POLLIN,0};
                assert(poll(&ev,1,5000)>0);
                a.drain();
            }
            assert(!a.fetchingNotes && a.state==Updates::Available && a.digest=="digest");
        };
        {
            auto words=language("ko");
            View v(640,480,words.lang);
            v.software(words,a);
            std::ofstream out("notes-footer.rgb",std::ios::binary);
            out.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        }
        again.tap(386,450);
        assert(a.notesPage==Updates::Preview);
        waitForNotes();
        assert(a.notes().tag=="v0.3.6" && a.notes().items.size()==noteCount);
        again.key(Key::B); again.key(Key::Y);
        assert(a.worker<0 && a.notes().tag=="v0.3.6");
        again.key(Key::B);
        a.message("available v0.2.12 123 digest");
        again.key(Key::Y);
        waitForNotes();
        assert(a.notes().items.empty() && a.notesPage==Updates::Preview);
        again.key(Key::B); assert(!a.reading() && a.state==Updates::Available && !a.confirm);
        again.tap(239,288); assert(a.confirm);
        again.key(Key::Y); again.key(Key::X); assert(a.confirm && !a.reading());
        again.key(Key::B);
        a.message("progress 50"); again.key(Key::X); again.key(Key::Y);
        assert(!a.reading() && a.busy());
        puts("PASS release notes once per version, touch, preview, lock, four languages and two panel sizes");
    }
    auto path=m.prefs.path;
    card_record rec{};
    assert(card_read(path.replace_extension(".play").c_str(),&rec));
    assert(rec.seconds==3629 && rec.last==29 && rec.sessions==2);
    assert(m.prefs.index(0,true)==2 && m.prefs.index(1,true)==1);
    assert(m.prefs.game.at("untouched")=="value" && !m.prefs.game.count("peel_fps"));
    auto pic=pngFile(path.replace_extension(".pin.png"));
    assert(pic.w==400 && pic.h==480 && pic.px[0]==32 && pic.px[240*400*4]==112);
    assert(pic.px[4*(400*240+40)+1]==40);
    {
        auto labels=language("ko");
        View v(640,480,labels.lang);
        v.settings(labels,games[0],m.prefs,false);
        m.prefs.move(1);
        v.settings(labels,games[0],m.prefs,false);
        assert(!v.nextTick && v.motion.fromY==v.motion.toY);
        std::ofstream f("settings-ko.rgb",std::ios::binary);
        f.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        m.prefs.move(-1);
    }
    // Check the very first draw, before any timer tick or additional input.
    for (int w : {640,1024}) {
        using S=peel::SettingsLayout;
        auto labels=language("en");
        View v(w,w*3/4,labels.lang);
        Catalog menu(games);
        menu.key(Key::X);
        menu.changePage(1);
        auto& p=menu.prefs;
        auto draw=[&] { v.settings(labels,games[0],p,false,&menu); };
        auto settle=[&] {
            auto now=v.motion.start+5;
            assert(!v.nextTick && v.motion.fromY==v.motion.toY);
            assert(v.animationTimeout(-1,now)==-1);
            assert(v.animationTimeout(600,now)==600);
            // The gutter must line up with the highlighted row, with no old marker.
            for (int i=0; i<p.visibleCount(1); ++i) {
                const int y=v.px(S::list+i*p.pitch()+(p.pitch()-S::rowGap)/2);
                const auto* row=v.panels[1].data()+y*w;
                const bool selected=p.row==p.rowAt(1,i);
                assert((row[v.px(29)]==v.ui(gold))==selected);
                assert(row[v.px(11)]==v.ui(selected?gold:ink));
            }
        };
        draw();
        menu.key(Key::DOWN); draw(); settle();
        menu.key(Key::UP); draw(); settle();
        menu.key(Key::DOWN); draw();
        menu.key(Key::DOWN); draw();
        menu.key(Key::UP); draw(); settle();
    }
    puts("PASS immediate settings marker after down, up and rapid reversal at 640 and 1024");
    m.key(Key::X);
    assert(m.editing);
    m.key(Key::Y);
    assert(m.prefs.local);
    auto saved=m.prefs.game;
    m.tap(507,440); m.tap(580,470); m.tap(618,440); m.tap(132,440);
    assert(m.editing && m.prefs.game==saved);
    m.tap(131,424);
    assert(!m.editing);
    m.prefs.local=false;
    {
        auto& p=m.prefs;
        p.row=peel::themeRow;
        assert(!p.light() && p.paged() && p.pitch()==peel::SettingsLayout::pitch(peel::SettingsLayout::pageRows));
        m.editing=true;
        m.tap(530,peel::SettingsLayout::list+p.pitch()+14);
        assert(p.row==peel::themeRow && p.light() && peel::Preferences().light());
        for (auto lang:{"en","ko","zh-cn","zh-hant"}) for(int w:{640,1024}) {
            auto l=language(lang);
            View v(w,w*3/4,l.lang);
            v.light=p.light();
            v.settings(l,games[0],p,false);
            assert(v.panels[0][0]==v.ui(ink) && v.ui(ink)!=ink);
            if (w==640) for (int s=0;s<2;++s) {
                std::ofstream f(string("light-")+lang+std::to_string(s)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[s].data()),w*w*3);
            }
        }
        m.tap(316,444); m.tap(323,444); m.tap(500,444); m.tap(507,444);
        assert(!m.credits && !m.updates.open && p.light());
        m.tap(410,444);
        assert(m.credits && !m.updates.open);
        m.key(Key::A); assert(!m.launch && m.credits);
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) {
            auto l=language(lang);
            View credits(640,480,l.lang);
            credits.light=true;
            credits.showCredits(l,"v0.1.5-dev");
            for(int i=0;i<2;i++) {
                std::ofstream f(string("credits-")+lang+std::to_string(i)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(credits.panels[i].data()),640*480*4);
            }
        }
        m.tap(440,448); assert(m.credits && m.welcome);
        m.key(Key::R);assert(m.guidePage==1);
        m.key(Key::B);assert(!m.welcome && m.credits && m.editing);
        m.tap(126,448); assert(!m.credits && m.editing);
        m.key(Key::SELECT); assert(m.credits);
        m.key(Key::B); assert(!m.credits && m.editing);
        puts("PASS Credits navigation, touch and back");
        // The pager turns both ways and Up / Down walk across the page break.
        assert(p.systemRows()<=2*peel::SettingsLayout::pageRows); // two pages, neither nearly empty
        m.tap(300,75); assert(p.pageStart(m.appRow)==8 && m.appRow==peel::AppOrder);
        m.tap(50,75); assert(p.pageStart(m.appRow)==0 && p.row==peel::interfaceRow);
        m.tap(50,75); assert(p.pageStart(m.appRow)==8);
        m.key(Key::UP); assert(p.pageStart(m.appRow)==0 && p.position()==6 && m.appRow==peel::AppVolume);
        m.key(Key::DOWN); assert(p.pageStart(m.appRow)==8 && m.appRow==peel::AppOrder);
        m.tap(180,peel::SettingsLayout::list+p.pitch()*6+14); assert(m.appRow==peel::AppMii);
        m.key(Key::DOWN); assert(!m.appRow && p.row==peel::interfaceRow);
        m.tap(180,peel::SettingsLayout::top-3); assert(p.row==peel::interfaceRow);
        m.key(Key::UP); assert(m.appRow==peel::AppMii);
        m.tap(180,peel::SettingsLayout::list+14);
        assert(p.row==peel::sections[3]-1 && m.appRow==peel::AppOrder);
        m.key(Key::UP);assert(m.appRow==peel::AppVolume);
        m.key(Key::UP);assert(!m.appRow);
        p.row=peel::themeRow; p.toggleScope();
        assert(p.row==peel::themeRow+1 && p.pitch()==46);
        p.toggleScope(); p.row=peel::themeRow; p.change(0);
        assert(!p.light() && !peel::Preferences().light());
        const int order[]={DISPLAY_COMMON,DISPLAY_RENDERER,DISPLAY_INPUT,DISPLAY_SYSTEM,DISPLAY_MANAGE};
        m.changePage(DISPLAY_COMMON);
        for(int tab=0;tab<DISPLAY_TABS;tab++){
            assert(m.settingsPage()==order[tab] && peel::settingsTab(m.settingsPage())==tab);
            m.key(Key::R);
        }
        assert(m.settingsPage()==DISPLAY_COMMON);
        for(int tab=DISPLAY_TABS-1;tab>=0;--tab) {
            m.key(Key::L);
            assert(m.settingsPage()==order[tab]);
        }
        for(int tab=0;tab<DISPLAY_TABS-1;++tab) {
            int section=order[tab];
            m.tap(80+120*(tab+1),30); assert(m.settingsPage()==order[tab+1]);
            m.tap(80+120*tab,30); assert(p.section()==section && !m.hub);
            for (auto tag:{"ko","en"}) {
                auto words=language(tag);
                View view(640,480,words.lang);
                view.settings(words,games[0],p,false);
                std::ofstream screen(string("tab-")+tag+std::to_string(section)+".rgb",std::ios::binary);
                screen.write(reinterpret_cast<char*>(view.panels[1].data()),640*480*4);
            }
            m.tap(131,440); assert(!m.editing);
            m.editing=true;
        }
        bool seen[DISPLAY_END]={};
        assert(display_advanced_count()==4);
        for(int group:std::initializer_list<int>{DISPLAY_COMMON,DISPLAY_RENDERER,DISPLAY_DETAIL,DISPLAY_DETAIL+1,DISPLAY_DETAIL+2,DISPLAY_DETAIL+3}) {
            const auto& page=*display_page(group);
            assert(page.count>0 && page.count+display_action_count(group)<=6);
            for(int j=0;j<page.count;j++) {
                int id=page.ids[j];
                assert(id<DISPLAY_END && !seen[id]);seen[id]=true;
                p.row=id;
                assert(p.section()==group && p.position()==j && p.rowAt(group,j)==id);
            }
        }
        for(int i=0;i<DISPLAY_END;i++)assert(seen[i]==(i<11 || i>=24));
        m.editing=true;m.changePage(DISPLAY_RENDERER);
        m.key(Key::DOWN);assert(p.row==FILTER_MODE && !p.local);
        m.key(Key::RIGHT);assert(p.index(p.row,false)==1);
        m.key(Key::Y);assert(p.local && p.index(p.row,true)==1);
        m.key(Key::RIGHT);assert(p.index(p.row,true)==2 && p.index(p.row,false)==1);
        m.key(Key::X);assert(p.index(p.row,true)==1 && !p.game.count("peel_screen_filter"));
        m.key(Key::Y);m.key(Key::X);assert(!p.local && p.index(p.row,false)==0);
        puts("PASS library LCD filter global setting, game override and inheritance");
        m.changePage(DISPLAY_RENDERER);
        m.key(Key::UP);assert(m.settingAction==DISPLAY_MORE);
        m.key(Key::A); assert(p.section()==DISPLAY_DETAIL);
        m.tap(240,75);assert(p.section()==DISPLAY_DETAIL+1);
        m.tap(60,75);assert(p.section()==DISPLAY_DETAIL); // the left arrow goes back
        assert(m.turnPage(-1) && p.section()==DISPLAY_DETAIL+3 && m.turnPage(1) && p.section()==DISPLAY_DETAIL);
        assert(m.turnPage(1) && p.section()==DISPLAY_DETAIL+1);
        m.key(Key::UP);assert(p.section()==DISPLAY_DETAIL && p.row==DISPLAY_VERT);
        assert(!p.local && p.index(DISPLAY_VERT,true)==0);
        m.key(Key::Y);assert(p.local);
        m.key(Key::RIGHT);assert(p.index(DISPLAY_VERT,true)==1 && p.index(DISPLAY_VERT,false)==0);
        assert(peel::read(p.path).at("peel_vert_plus")=="auto");
        for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
            auto words=language(tag);
            View v(w,w*3/4,words.lang);
            v.settings(words,games[0],p,false,&m);
            rnds::TextStyle style{v.font,float(v.px(18))};
            char lines[3][HELP_BYTES];
            int n=help_wrap(peel::options[p.row].help.get(words.lang),v.px(514),lines,3,[](const char* text,void* ctx) {
                auto& st=*static_cast<rnds::TextStyle*>(ctx);
                return int(std::ceil(rnds::layoutLine(rnds::utf8to32(text),st).width));
            },&style);
            assert(n>0 && !strstr(lines[n-1],"…"));
            if(w==640)for(int j=0;j<2;++j) {
                std::ofstream f("vert-"+string(tag)+std::to_string(j)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[j].data()),w*w*3);
            }
        }
        m.key(Key::RIGHT);assert(peel::read(p.path).at("peel_vert_plus")=="on");
        m.key(Key::X);assert(!peel::read(p.path).count("peel_vert_plus"));
        m.key(Key::Y);assert(!p.local && p.index(DISPLAY_VERT,true)==0);
        puts("PASS Vert+ profile Auto, On and reset to inherited Off");
        m.key(Key::DOWN);assert(p.section()==DISPLAY_DETAIL+1 && p.row==3);
        m.key(Key::B);assert(p.section()==DISPLAY_RENDERER && m.settingAction==DISPLAY_MORE);
        m.key(Key::L);assert(p.section()==DISPLAY_COMMON);
        m.key(Key::L);assert(m.hub);
        m.key(Key::R);assert(!m.hub && p.row==0);
        m.key(Key::Y);assert(p.local);
        m.key(Key::UP);assert(m.settingAction==DISPLAY_ADVICE);
        auto savedProfile=p.game;
        Feedback feedback(m);
        m.key(Key::X);m.key(Key::Y);
        assert(p.game==savedProfile && p.local && m.settingAction==DISPLAY_ADVICE);
        m.key(Key::UP);assert(feedback.after(m)==peel::Cue::Move);
        m.key(Key::DOWN);
        m.key(Key::A);assert(m.lab.open && m.lab.page==2);
        m.key(Key::B);assert(m.editing && p.local && m.settingAction==DISPLAY_ADVICE);
        m.tap(420,peel::SettingsLayout::list+p.pitch()*4+10);
        assert(m.lab.open && m.lab.page==3 && !m.editing);
        m.key(Key::B);assert(m.editing && p.local && m.settingAction==DISPLAY_SCALE);
        m.changePage(DISPLAY_COMMON);m.key(Key::Y);assert(!p.local);
        // L2 and R2 stay with the tabs where a list has one page, and with whatever is open above the list.
        assert(!m.turnPage(1));
        m.changePage(DISPLAY_DETAIL);m.vulkan.open=1;assert(!m.turnPage(1));m.vulkan.open=0;
        {
            peel::Preferences b;
            b.shared=p.shared;b.global.clear();b.system.clear();
            b.preset.clear();b.game.clear();b.gameLookahead=false;
            assert(b.blocked(5)==BLOCK_SGSR && b.blocked(FILTER_STRENGTH)==BLOCK_FILTER && b.blocked(FILTER_SCREEN)==BLOCK_COLOR);
            assert(b.blocked(DISPLAY_LOOKAHEAD)==BLOCK_SKIP && b.blocked(DISPLAY_VK_DRIVER)==BLOCK_VULKAN && !b.blocked(24) && !b.blocked(DISPLAY_VERT));
            b.global={{"peel_upscaling","sgsr1"},{"peel_color_correction","on"},{"peel_shader_freeze","skip"}};
            assert(!b.blocked(5) && b.blocked(FILTER_STRENGTH)==BLOCK_FILTER && !b.blocked(FILTER_SCREEN) && !b.blocked(DISPLAY_LOOKAHEAD));
            // A game's own choice counts only while its settings are shown.
            b.game={{"peel_renderer","vulkan"},{"peel_screen_filter","soft"}};
            assert(!b.blocked(24) && b.blocked(FILTER_STRENGTH));
            b.local=true;
            for(int i:{24,25,27,28,30,int(DISPLAY_LOOKAHEAD)})assert(b.blocked(i)==BLOCK_OPENGL);
            assert(!b.blocked(10) && !b.blocked(29) && !b.blocked(DISPLAY_VK_DRIVER) && !b.blocked(FILTER_STRENGTH));
            for(auto tag:{"ko","en","zh-cn","zh-hant"}) {
                auto words=language(tag);
                b.row=24;
                View v(640,480,words.lang);
                v.settings(words,games[0],b,false);
                for(int j=0;j<2;j++) {
                    std::ofstream f("blocked-"+string(tag)+std::to_string(j)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[j].data()),640*480*4);
                }
            }
        }
        puts("PASS rows without effect name the reason, L2 and R2 turn pages in the library");
        m.changePage(DISPLAY_COMMON);
        puts("PASS General and Graphics cover every graphics key once, tab and section navigation");
        puts("PASS settings tab order, centered pager and consistent footer touch bounds");
        m.editing=false; p.row=0;
    }
    {
        using S=peel::SettingsLayout;
        Catalog layout(games);
        layout.key(Key::X);
        auto& p=layout.prefs;
        for(bool local:{false,true}) {
            p.local=local;
            for(int group:std::initializer_list<int>{DISPLAY_COMMON,DISPLAY_RENDERER,DISPLAY_SYSTEM,DISPLAY_INPUT,DISPLAY_DETAIL+3,DISPLAY_DETAIL+2,DISPLAY_DETAIL+1,DISPLAY_DETAIL}){
                layout.changePage(group);
                int count=p.visibleCount(group)+(group==3?2:group==2?p.systemExtras():0);
                if(p.paged()){layout.tap(300,75);count-=S::pageRows;}
                int end=S::list+count*p.pitch()-p.rowGap();
                assert(end+display_action_count(group)*p.pitch()+S::footerGap<=S::top);
                assert(end+S::footerGap<=S::top);
                layout.tap(170,end-1);
                assert(p.row==p.rowAt(group,p.visibleCount(group)-1));
                assert(layout.appRow==(group==2?p.systemExtras():0));
                if(!local)for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
                    auto words=language(tag);
                    View v(w,w*3/4,words.lang);
                    v.light=w==1024;
                    v.settings(words,games[0],p,false,&layout);
                    if(group==2){
                        // Only the row text falls inside each horizontal range.
                        for(int i=0;i<count;i++)for(int x:{69,378}){
                            int y=v.px(S::list+i*p.pitch()),h=v.px(p.pitch()-p.rowGap());
                            auto bg=v.panels[1][y*w+v.px(64)];
                            int first=h,last=-1;
                            for(int j=0;j<h;j++)for(int k=v.px(x);k<v.px(x+(x==69?280:198));k++)
                                if(v.panels[1][(y+j)*w+k]!=bg){first=std::min(first,j);last=std::max(last,j);}
                            assert(first<=last && std::abs(first-(h-last-1))<=2);
                        }
                    }
                    if(display_page(group) || words.lang==peel::KO || words.lang==peel::EN) {
                        std::ofstream shot("icons-library-"+string(tag)+"-"+std::to_string(w)+"-"+std::to_string(group)+".rgb",std::ios::binary);
                        shot.write(reinterpret_cast<char*>(v.panels[1].data()),w*w*3);
                    }
                }
                if(group==DISPLAY_COMMON)assert(p.row==peel::modRow);
                if(group==DISPLAY_DETAIL+2) {
                    assert(p.row==peel::gpuRow);
                    layout.tap(580,end-p.pitch()-16);
                    assert(p.row==peel::halfRow && p.index(p.row,local)==1 && (!local || !p.index(p.row,false)));
                    layout.tap(580,S::top+20);
                    assert(!p.failed && p.index(p.row,false)==0);
                    p.row=peel::gpuRow;
                    assert(p.index(p.row,local)==1);
                    p.change(-1);
                    assert(!p.failed && !p.index(p.row,local) && p.index(p.row,false)==local);
                    p.change(0);
                    assert(!p.failed && p.index(p.row,local)==1);
                }
                if(group==3) {
                    assert(peel::options[p.row].key=="peel_r2_tilt" && !p.index(p.row,local));
                    layout.key(Key::UP);
                    assert(peel::options[p.row].key=="peel_ff_audio" && !p.index(p.row,local));
                    layout.key(Key::RIGHT);
                    assert(p.index(p.row,local)==1 && (!local || !p.index(p.row,false)));
                    for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
                        auto words=language(tag);
                        View v(w,w*3/4,words.lang);
                        v.settings(words,games[0],p,false,&layout);
                        if(w==640 && local)for(int j=0;j<2;j++) {
                            std::ofstream f("ff-audio-"+string(tag)+std::to_string(j)+".rgb",std::ios::binary);
                            f.write(reinterpret_cast<char*>(v.panels[j].data()),w*w*3);
                        }
                    }
                    p.change(0);
                    assert(!p.index(p.row,local));
                    layout.key(Key::DOWN);
                    assert(peel::options[p.row].key=="peel_r2_tilt");
                    layout.key(Key::RIGHT);
                    assert(p.index(p.row,local)==1 && (!local || !p.index(p.row,false)));
                    for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
                        auto words=language(tag);
                        View v(w,w*3/4,words.lang);
                        v.settings(words,games[0],p,false,&layout);
                        if(local && w==640)for(int j=0;j<2;j++) {
                            std::ofstream f("tilt-"+string(tag)+std::to_string(j)+".rgb",std::ios::binary);
                            f.write(reinterpret_cast<char*>(v.panels[j].data()),w*w*3);
                        }
                    }
                    layout.key(Key::RIGHT);
                    assert(p.index(p.row,local)==2 && p.value(p.row,peel::KO).find("L2")!=string::npos);
                    layout.key(Key::X);
                    assert(!p.index(p.row,local));
                    puts("PASS tilt button off, R2 and L2 and reset, localized help and controls");
                }
                if(group==DISPLAY_RENDERER) {
                    // Graphics API: first on its page, OpenGL unless chosen, for all games or for one.
                    const int row=p.row;
                    p.row=p.first(group);
                    assert(p.row==peel::rendererRow && !p.index(p.row,local) && p.value(p.row,peel::EN)=="OpenGL");
                    std::ofstream(peel::rendererMark)<<"old failure";
                    const auto saved=p.local?p.game:p.global;
                    const auto file=p.local?p.path:p.defaults;
                    layout.key(Key::RIGHT);
                    assert(layout.vulkan.open && !p.index(p.row,local));
                    layout.key(Key::Y); layout.key(Key::R); layout.key(Key::X);
                    layout.tap(570,120); // underlying API row
                    assert(layout.vulkan.open && p.local==local && p.row==peel::rendererRow);
                    for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
                        auto words=language(tag);
                        View v(w,w*3/4,words.lang);
                        v.light=w==1024;
                        v.settings(words,games[0],p,false,&layout);
                        assert(v.panels[1][v.px(347)*w+v.px(550)]==v.ui(gold));
                        std::ofstream out("vulkan-"+string(tag)+(local?"-game-":"-global-")+std::to_string(w)+".rgb",std::ios::binary);
                        out.write(reinterpret_cast<char*>(v.panels[1].data()),w*w*3);
                        if(!local && w==640) {
                            auto lower=v.panels[1];
                            v.settings(words,games[0],p,true,&layout);
                            assert(!std::equal(lower.begin()+268*w,lower.begin()+300*w,
                                               v.panels[1].begin()+268*w));
                        }
                    }
                    layout.key(Key::B);
                    assert(!layout.vulkan.open && layout.editing);
                    layout.key(Key::LEFT);
                    assert(layout.vulkan.open);
                    layout.tap(160,350);
                    assert(!layout.vulkan.open && fs::exists(peel::rendererMark));
                    assert(saved==(local?p.game:p.global) && peel::unchanged(file,saved));
                    layout.tap(575,120);
                    assert(layout.vulkan.open && fs::exists(peel::rendererMark));
                    if(local)layout.tap(440,350);
                    else layout.key(Key::A);
                    assert(!layout.vulkan.open);
                    assert(!p.failed && p.index(p.row,local)==1 && (!local || !p.index(p.row,false)));
                    assert(!fs::exists(peel::rendererMark));
                    assert((local?p.game:p.global).at("peel_renderer")=="vulkan");
                    for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}) {
                        auto words=language(tag);
                        View v(w,w*3/4,words.lang);
                        v.settings(words,games[0],p,false,&layout);
                        rnds::TextStyle style{v.font,float(v.px(18))};
                        char lines[3][HELP_BYTES];
                        int n=help_wrap(peel::options[p.row].help.get(words.lang),v.px(514),lines,3,[](const char* text,void* ctx) {
                            auto& st=*static_cast<rnds::TextStyle*>(ctx);
                            return int(std::ceil(rnds::layoutLine(rnds::utf8to32(text),st).width));
                        },&style);
                        assert(n>0 && !strstr(lines[n-1],"…"));
                        if(w==640)for(int j=0;j<2;j++) {
                            std::ofstream f("api-"+string(tag)+(local?"-game":"")+std::to_string(j)+".rgb",std::ios::binary);
                            f.write(reinterpret_cast<char*>(v.panels[j].data()),w*w*3);
                        }
                    }
                    if(!local) {
                        // Resetting a game-specific OpenGL override can enable global Vulkan.
                        layout.key(Key::Y);
                        layout.key(Key::A);
                        assert(p.local && !layout.vulkan.open && !p.index(p.row,true));
                        layout.key(Key::X);
                        assert(layout.vulkan.open && !p.index(p.row,true));
                        layout.key(Key::B);
                        assert(p.game.at("peel_renderer")=="opengl");
                        layout.key(Key::X);layout.key(Key::A);
                        assert(!layout.vulkan.open && !p.game.count("peel_renderer") && p.index(p.row,true)==1);
                        layout.key(Key::Y);
                    }
                    (local?p.game:p.global)["peel_renderer"]="something else";
                    assert(!p.index(p.row,local));
                    (local?p.game:p.global)["peel_renderer"]="vulkan";
                    layout.key(Key::X);
                    assert(!p.failed && !p.index(p.row,local) && !(local?p.game:p.global).count("peel_renderer"));
                    p.row=row;
                    puts("PASS Vulkan confirmation, cancel, touch, scope, reset, retry after failure and four languages");
                }
                if(group!=DISPLAY_DETAIL+1)continue;
                assert(peel::options[p.row].key=="peel_shader_cache");
                auto original=p.value(p.row,peel::EN);
                layout.tap(580,end);
                layout.tap(580,S::top-1);
                assert(p.value(p.row,peel::EN)==original);
                layout.tap(580,end-20);
                assert(p.value(p.row,peel::EN)!=original);
                layout.tap(580,S::top+20);
                assert(p.value(p.row,peel::EN)==original);
                for(auto tag:{"ko","en","zh-cn","zh-hant"})for(int w:{640,1024}){
                    auto words=language(tag);
                    View v(w,w*3/4,words.lang);
                    v.settings(words,games[0],p,false,&layout);
                    const auto& panel=v.panels[1];
                    for(int y=v.px(end)+1;y<v.px(S::top)-1;y++)
                        for(int x=v.px(22);x<v.px(618);x++)assert(panel[y*w+x]==panel[y*w+v.px(22)]);
                    if(!local && w==640){
                        std::ofstream info(string("cache-help-")+tag+".rgb",std::ios::binary);
                        info.write(reinterpret_cast<const char*>(v.panels[0].data()),w*w*3);
                        std::ofstream f(string("cache-")+tag+".rgb",std::ios::binary);
                        f.write(reinterpret_cast<const char*>(panel.data()),w*w*3);
                    }
                }
            }
        }
        puts("PASS last row, footer gap and shader cache taps for global and per-game settings");
    }
    puts("PASS light theme, global scope, touch, persistence and reset");
    puts("PASS settings touch boundaries and no reset outside the keycap button");
    Feedback open(m);
    m.tap(331,146);
    assert(m.cardOpen && open.after(m)==peel::Cue::Select);
    auto words=language("ko");
    for (int w:{640,1024}) {
        View v(w,w*3/4,words.lang);
        v.render(words,m);
        assert(v.panels[0][w*(v.px(49))]>>16==32);
        assert(v.panels[1][w*v.px(100)+v.px(51)]>>16==112);
        if (w==640) {
            std::ofstream f("library-ko.rgb",std::ios::binary);
            f.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        }
        m.key(Key::R);
        assert(m.index()==1 && m.prefs.index(0,true)==1);
        auto other=m.prefs.path;
        assert(!fs::exists(other.replace_extension(".play")));
        v.render(words,m);
        m.key(Key::L);
    }
    {
        View light(640,480,words.lang);
        light.light=true;
        light.render(words,m);
        assert(light.panels[0][640*49]>>16==32);
        assert(light.panels[1][640*100+51]>>16==112);
        Catalog example(games);
        light.render(words,example);
        for(int i=0;i<2;++i) {
            std::ofstream f("library-light"+std::to_string(i)+".rgb",std::ios::binary);
            f.write(reinterpret_cast<char*>(light.panels[i].data()),640*480*4);
        }
    }
    test_session_tools();
    test_updates021();
    test_game_fonts();
    test_console_info();
    test_lab(m);
    test_advice();
    test_learning();
    Feedback back(m);
    m.key(Key::B);
    assert(!m.cardOpen && !m.launch && back.after(m)==peel::Cue::Back);
    m.key(Key::MENU);
    assert(m.cardOpen);
    m.key(Key::MENU);
    assert(!m.cardOpen);
    m.tap(61,135);
    m.tap(304,426);
    assert(m.launch);
    vector<Item> empty;
    Catalog blank(empty);
    blank.tap(331,146);
    assert(!blank.cardOpen);
    {
        // Test installed base-title discovery with synthetic TMD and NCCH headers.
        auto root=fs::canonical(".")/"installed";
        auto folder=root/"00123400/content";
        fs::create_directories(folder);
        uint8_t ncch[512]={}, tmd[0x140+0x9c4+48]={};
        memcpy(ncch+0x100,"NCCH",4);
        uint64_t id=0x0004000000123400ULL;
        memcpy(ncch+0x118,&id,8);
        tmd[1]=1;tmd[3]=4;tmd[0x140+0x9f]=1;
        for(int i=0;i<8;i++) tmd[0x140+0x4c+i]=id>>(56-i*8);
        tmd[0x140+0x9c4+3]=0x55;
        std::ofstream(folder/"00000055.app",std::ios::binary).write((char*)ncch,sizeof ncch);
        std::ofstream(folder/"00000002.app",std::ios::binary).write((char*)ncch,sizeof ncch);
        std::ofstream(folder/"00000001.tmd",std::ios::binary).write((char*)tmd,sizeof tmd);
        vector<Item> installed;installedGames(installed,root);
        assert(installed.size()==1 && installed[0].file.filename()=="00000055.app");
        auto capture=[&](Catalog& c,string name) {
            for(auto tag:{"ko","en","zh-cn","zh-hant"}) for(int width:{640,1024}) {
                auto l=language(tag); View v(width,width*3/4,l.lang);
                if(c.editing)v.settings(l,games[0],c.prefs,false,&c);
                else v.render(l,c);
                if(width==640 || name.find("mapping")==0 || name.find("cheat")==0)for(int i=0;i<2;i++) {
                    std::ofstream out(string(width==640?"new-":"wide-")+name+tag+std::to_string(i)+".rgb",std::ios::binary);
                    out.write((char*)v.panels[i].data(),width*width*3);
                }
            }
        };
        {
            vector<Item> same={{"A/game.3ds","game","SD 1  /  A/game.3ds"},
                               {"B/game.3ds","game","SD 1  /  B/game.3ds"}};
            Catalog c(same);
            auto first=c.keys[0],second=c.keys[1];
            assert(first!=second && peel::saveName(first,"  '별' = 1  ",false));
            auto names=peel::read(peel::namesPath);
            assert(peel::displayName(names,first)=="'별' = 1" && peel::displayName(names,second).empty());
            c.key(Key::X);c.changePage(3);c.key(Key::DOWN);assert(c.mapFocus);
            c.key(Key::Y);assert(c.prefs.local);
            c.key(Key::A);auto& edit=c.mapping;assert(edit.open && edit.local);
            for(int width:{640,1024}){
                View v(width,width*3/4,peel::KO);
                auto pixel=[&](int x,int y){return v.panels[0][v.px(y)*width+v.px(x)]&0xffffff;};
                v.drawButtons(edit,peel::KO);
                assert(pixel(112,272)==gold && pixel(112,175)==0x393a44);
                for(int panel:{0,1}){
                    std::ofstream file("map-"+std::to_string(width)+"-"+std::to_string(panel)+".rgb",std::ios::binary);
                    file.write((char*)v.panels[panel].data(),width*width*3);
                }
                edit.rx=24000;
                v.drawButtons(edit,peel::KO);
                assert(pixel(537,282)==(width==640?0x79dfc2u:0x222328u));
                edit.rx=0;
            }
            for(int i:{MAP_L3_ROW,MAP_R3_ROW}){
                edit.row=i;edit.activate(c.prefs);
                assert(edit.option(0)==map_sources[i] && edit.option(1)==MAP_OFF);
                c.key(Key::B);
            }
            assert(peel::resolveMap({{"peel_map_l3","off"}}).target[MAP_L3_ROW]==MAP_OFF);
            assert(peel::resolveMap({{"peel_map_l3","a"}}).target[MAP_L3_ROW]==8);
            assert(peel::resolveMap({{"peel_map_l3","off"}},{{"peel_map_l3","l3"}}).target[MAP_L3_ROW]==14);
            c.tap(50,128);assert(edit.page==peel::ButtonEditor::Choices && edit.count()==5);
            assert(edit.option(2)==MAP_CSTICK && edit.option(3)==MAP_RIGHT && edit.option(4)==MAP_OFF);
            c.tap(50,200);
            assert(edit.draft.target[1]==MAP_CSTICK && edit.draft.target[0]==MAP_STICK);
            c.key(Key::START);
            auto camera=peel::read(c.prefs.path);
            assert(camera.at("peel_map_dpad")=="c_stick" && !camera.count("peel_map_circle"));
            assert(peel::resolveMap(c.prefs.global,camera).target[1]==MAP_CSTICK);
            assert(peel::resolveMap(c.prefs.global).target[1]==MAP_DPAD);
            assert(peel::resolveMap(camera,{{"peel_map_dpad","off"}}).target[1]==MAP_OFF);
            assert(peel::resolveMap({{"peel_map_circle","c_stick"}}).target[0]==MAP_STICK);
            c.key(Key::A);assert(edit.draft.target[1]==MAP_CSTICK);
            c.tap(50,128);assert(edit.option(edit.cursor)==MAP_CSTICK);
            // With the physical right stick disabled the Plus layout has four choices.
            auto dualLayout=edit;
            edit.rightMode=3;
            edit.activate(c.prefs);
            assert(edit.count()==4 && edit.cursor==2 && edit.option(2)==MAP_CSTICK && edit.option(3)==MAP_OFF);
            capture(c,"mapping-cstick");
            c.tap(50,250);
            assert(edit.draft.target[1]==MAP_OFF);
            c.tap(50,128);
            assert(edit.cursor==3 && edit.option(edit.cursor)==MAP_OFF);
            edit=dualLayout;
            c.tap(50,250);assert(edit.draft.target[1]==MAP_RIGHT && edit.draft.target[0]==MAP_STICK);
            c.key(Key::START);
            assert(peel::read(c.prefs.path).at("peel_map_dpad")=="right_swap");
            c.key(Key::A);assert(edit.draft.target[1]==MAP_RIGHT);
            {
                auto disabled=edit;
                disabled.rightMode=3;
                disabled.row=1;
                disabled.activate(c.prefs);
                assert(disabled.count()==4 && disabled.option(disabled.cursor)==MAP_DPAD);
                assert(disabled.activeTarget(1)==MAP_DPAD && disabled.draft.target[1]==MAP_RIGHT);
                assert(disabled.option(2)==MAP_CSTICK && disabled.option(3)==MAP_OFF);
                disabled.rightMode=2;
                assert(disabled.activeTarget(1)==MAP_RIGHT && disabled.count()==5);
            }
            {
                // L2 and R2 alone offer the face-button C-Stick, first in the list.
                auto kept=edit;
                for(int row:{MAP_L2_ROW,MAP_R2_ROW}) {
                    edit.row=row;edit.activate(c.prefs);
                    assert(edit.count()==16 && edit.option(0)==MAP_CAMERA && edit.option(1)==8 && edit.option(15)==MAP_OFF);
                    assert(edit.option(edit.cursor)==map_sources[row]);
                    edit.cursor=0;
                    if(row==MAP_L2_ROW)capture(c,"mapping-camera-list");
                    c.key(Key::A);
                    assert(edit.page==peel::ButtonEditor::Grid && edit.draft.target[row]==MAP_CAMERA && !edit.duplicate(row));
                }
                edit.row=6;edit.activate(c.prefs);assert(edit.count()==15 && edit.option(0)==8);c.key(Key::B);
                edit.row=MAP_L2_ROW;capture(c,"mapping-camera");
                // Tilt on L2 and camera on R2, then the other way round.
                for(int mode:{2,1}) {
                    edit.tilt=mode;edit.row=edit.tiltRow();
                    assert(edit.row==(mode==2?MAP_L2_ROW:MAP_R2_ROW));
                    capture(c,mode==2?"mapping-tilt-l2":"mapping-tilt-r2");
                }
                edit.tilt=0;edit.row=MAP_L2_ROW;
                c.key(Key::START);assert(!edit.open);
                auto saved=peel::read(c.prefs.path);
                assert(saved.at("peel_map_zl")=="c_stick_face" && saved.at("peel_map_zr")=="c_stick_face");
                auto m=peel::resolveMap(c.prefs.global,saved);
                assert(m.target[MAP_L2_ROW]==MAP_CAMERA && m.target[MAP_R2_ROW]==MAP_CAMERA && map_virtual_cstick(&m));
                m=peel::resolveMap({{"peel_map_l","c_stick_face"},{"peel_map_a","c_stick_face"},{"peel_map_dpad","c_stick_face"}});
                assert(m.target[6]==10 && m.target[2]==8 && m.target[1]==MAP_DPAD && !map_virtual_cstick(&m));
                c.key(Key::A);
                for(int row:{MAP_L2_ROW,MAP_R2_ROW}){edit.row=row;c.key(Key::X);}
                c.key(Key::START);assert(!peel::read(c.prefs.path).count("peel_map_zl"));
                c.key(Key::A);assert(edit.open && edit.draft.target[MAP_L2_ROW]==12 && kept.draft.target[1]==edit.draft.target[1]);
            }
            c.tap(55,365);assert(edit.draft.target[0]==MAP_DPAD);
            c.tap(66,165);assert(edit.page==peel::ButtonEditor::Choices);
            c.key(Key::DOWN);
            assert(edit.sharedWith(2,edit.option(edit.cursor))==3 && edit.sharedWith(2,MAP_OFF)<0);
            capture(c,"mapping-share");
            c.key(Key::A);assert(edit.duplicate(2));
            capture(c,"mapping");
            c.key(Key::START);assert(!edit.open);
            auto saved=peel::read(c.prefs.path);
            assert(saved.at("peel_map_a")=="b" && saved.at("peel_map_circle")=="dpad");
            c.select(1);c.changePage(3);c.key(Key::DOWN);c.key(Key::Y);
            c.key(Key::A);assert(edit.draft.target[0]==MAP_STICK);
            c.tap(279,375);assert(edit.page==peel::ButtonEditor::Sources);
            // The pause-menu test has already left another custom layout.
            auto it=std::find_if(edit.sources.begin(),edit.sources.end(),[](const auto& src){
                return src.label.find("별")!=string::npos;
            });
            assert(it!=edit.sources.end());
            for(auto from=edit.sources.begin();from!=it;++from)c.key(Key::DOWN);
            c.key(Key::A);assert(edit.draft.target[0]==MAP_DPAD);
            assert(edit.custom[0] && edit.custom[1] && edit.custom[2] && !edit.custom[4]);
            c.key(Key::B);assert(peel::read(c.prefs.path).empty());
            c.key(Key::A);c.tap(279,375);assert(edit.page==peel::ButtonEditor::Sources);
            for(size_t i=0;i<edit.sources.size() && edit.sources[edit.cursor].label.find("별")==string::npos;++i)
                c.key(Key::DOWN);
            assert(edit.sources[edit.cursor].label.find("별")!=string::npos);
            c.key(Key::A);c.key(Key::START);
            auto copy=peel::read(c.prefs.path);
            assert(copy.at("peel_map_a")=="b" && !copy.count("peel_map_x"));
            auto future=peel::resolveMap({{"peel_map_x","y"}},copy);
            assert(future.target[4]==1 && future.target[2]==0);
            c.key(Key::A);c.tap(513,370);c.key(Key::A);c.key(Key::START);
            assert(peel::read(c.prefs.path).empty());
            assert(peel::saveName(first,"",true));
            assert(peel::displayName(peel::read(peel::namesPath),first).empty());
            puts("PASS copied mapping inherits later global changes and names restore independently");
            c.select(0);c.changePage(3);c.key(Key::DOWN);c.key(Key::Y);
            c.key(Key::A);c.tap(513,370);c.key(Key::A);c.key(Key::START);
            assert(peel::read(c.prefs.path).empty());
            puts("PASS mapping editor scope, copy preview, duplicate warning, reset, same-name files");
        }
        // Run the real management subprocess against an isolated fake title list.
        {
            Catalog manageBlank(games);
            manageBlank.key(Key::X);manageBlank.changePage(5);
            std::ofstream("runtime/peel-cia")<<"#!/bin/sh\n[ \"$1\" = list ]\n";
            chmod("runtime/peel-cia",0700);
            manageBlank.tap(270,444);
            auto& t=manageBlank.tools;
            auto waitList=[&] {
                while(t.busy()) {
                    pollfd e{t.fd,POLLIN,0};
                    assert(poll(&e,1,10000)>0);t.drain();
                }
                if(!t.notice.empty())fprintf(stderr,"list reply: %s %s\n",t.reason.c_str(),t.reply.c_str());
                assert(t.notice.empty());
            };
            waitList();assert(t.page==4 && !t.visibleContent());
            manageBlank.key(Key::B);
            assert(manageBlank.editing && manageBlank.hub);
            std::ofstream("runtime/peel-cia")<<R"TEST(#!/usr/bin/python3
import json,os,sys
from pathlib import Path
assert sys.argv[1:] == ["list"]
base=Path(os.environ["PEEL_SAVE"])
assert base.resolve()==Path("data/peel/save").resolve()
for i in range(5):
    tid="00040000%08x"%(i+1)
    (base/"Azahar/sdmc/Nintendo 3DS"/("0"*32)/("0"*32)/"title"/tid[:8]/tid[8:]/"content").mkdir(parents=True,exist_ok=True)
    print(json.dumps(dict(title_id=tid,kind="game",version=1,bytes=5248,name="Test Title "+str(i))))
)TEST";
            chmod("runtime/peel-cia",0700);
            fs::create_directories("data/peel/save");
            manageBlank.key(Key::X);waitList();
            assert(t.total==5 && t.visibleContent()==4 && t.contents[0].name=="Test Title 0");
            manageBlank.key(Key::UP);waitList();assert(t.offset==4 && t.visibleContent()==1);
            manageBlank.tap(565,35);waitList();assert(t.offset==0);
            manageBlank.tap(82,160);assert(t.row==1 && !t.armed);
            manageBlank.tap(500,440);manageBlank.tap(500,440);
            assert(t.armed && !t.busy());
            capture(manageBlank,"remove");
            manageBlank.key(Key::DOWN);assert(t.row==2 && !t.armed);
            manageBlank.key(Key::X);assert(!t.busy());
            manageBlank.key(Key::A);manageBlank.key(Key::A);
            assert(t.armed && !t.busy());
            manageBlank.key(Key::B);assert(!t.armed && t.open);
            manageBlank.key(Key::B);assert(manageBlank.hub && !t.open);
            fs::remove("runtime/peel-cia");
            puts("PASS installed content, empty, 5 entries, pagination, cancel, double tap and repeat guards");
        }
        // ROM trash (#60) through the real subprocess, with disposable files only.
        {
            const auto base=fs::canonical(".")/"data/roms/3ds";
            fs::create_directories(base/"RPG");
            for(auto f:{"RPG/First Game.3ds","Second Game.cci","Third Game.3dsx"})std::ofstream(base/f)<<string(5000,'x');
            auto reload=[&]{
                vector<Item> items;scan(items,fs::path(base),"SD 1");
                std::sort(items.begin(),items.end(),[](auto& a,auto& b){return a.title<b.title;});return items;
            };
            auto items=reload();assert(items.size()==3);
            // The BananaOS game list names a file, perhaps by another path. Packages and the input test are never started.
            assert(items[findGame(items,base/"RPG/../RPG/First Game.3ds")].title=="First Game");
            assert(findGame(items,base/"Second Game.cci")==1 && findGame(items,base/"missing.3ds")==-1);
            std::ofstream(base/"Package.cia")<<"x";
            assert(findGame({{base/"Package.cia","Package","SD 1  /  Package.cia"}},base/"Package.cia")==-1);
            fs::remove(base/"Package.cia");
            auto wait=[](Catalog& c){
                while(c.tools.busy()){pollfd e{c.tools.fd,POLLIN,0};assert(poll(&e,1,10000)>0);c.tools.drain();}
                c.toolsDone();
            };
            {
                Catalog c(items);auto& t=c.tools;
                c.manage();wait(c);
                assert(t.page==0 && t.canTrash() && t.count()==3 && t.trashRow()==2);
                capture(c,"trash-details");
                c.key(Key::UP);assert(t.row==2);
                c.key(Key::A);assert(t.page==6 && t.armed && !t.busy());
                capture(c,"trash-confirm");
                for(auto k:{Key::A,Key::A,Key::START,Key::Y,Key::DOWN})c.key(k);
                assert(t.page==6 && !t.busy());
                c.tap(500,440);assert(!t.busy() && !c.namesChanged);
                c.key(Key::B);assert(t.open && t.page==0 && t.row==2 && !t.armed && fs::exists(items[0].file));
                c.tap(200,88+2*62+10);assert(t.page==6);
                c.tap(280,440);assert(t.busy());wait(c);
                assert(c.namesChanged && !t.open && c.reloadKey()==c.keys[1]);
                assert(!fs::exists(items[0].file) && reload().size()==2);
            }
            auto empties=vector<Item>{};
            Catalog c(empties);auto& t=c.tools;
            c.key(Key::X);c.changePage(5);c.key(Key::SELECT);wait(c);
            assert(t.page==7 && t.visibleTrash()==1 && t.trashed[0].path=="RPG/First Game.3ds" && t.trashed[0].bytes==5000);
            capture(c,"trash-list");
            c.key(Key::Y);assert(!t.busy());
            c.key(Key::X);c.key(Key::X);c.key(Key::A);assert(!t.busy() && !t.armed);
            c.tap(280,440);c.tap(280,440);assert(t.armed && !t.busy());
            capture(c,"trash-erase");
            c.key(Key::B);assert(t.open && !t.armed);
            // Something else took the place: the copy in the trash and the new file both stay.
            std::ofstream(items[0].file)<<"new";
            c.key(Key::A);wait(c);
            assert(t.notice=="error" && t.reason=="exists" && t.visibleTrash()==1 && fs::file_size(items[0].file)==3);
            capture(c,"trash-conflict");
            fs::remove(items[0].file);
            c.key(Key::A);wait(c);
            assert(t.notice=="restored" && !t.visibleTrash() && fs::file_size(items[0].file)==5000 && !c.namesChanged);
            capture(c,"trash-empty");
            c.key(Key::B);
            assert(!t.open && c.namesChanged && c.reloadKey()==peel::profile(items[0].source).stem().string());
            assert(reload().size()==3);
            // Permanent deletion: X asks, only Y confirms.
            LibraryTools direct;slot_set none{};
            auto run=[&]{while(direct.busy()){pollfd e{direct.fd,POLLIN,0};assert(poll(&e,1,10000)>0);direct.drain();}};
            direct.show(&items[1],none);run();direct.row=direct.trashRow();
            direct.press(Key::A,c.prefs);direct.press(Key::X,c.prefs);run();assert(direct.removed);
            direct.show(nullptr,none,7);run();assert(direct.total==1);
            direct.press(Key::X,c.prefs);direct.press(Key::Y,c.prefs);run();
            assert(direct.notice=="erased" && !direct.total && direct.restoredKey.empty() && reload().size()==2);
            LibraryTools other;
            other.file="x.cia";other.package=true;assert(!other.canTrash());
            other.package=false;other.file="00000001.app";assert(!other.canTrash() && other.trashRow()==-1);
            fs::remove_all("data/roms");
            puts("PASS ROM trash: review, cancel, move, reload, conflict, restore, permanent delete and repeat guards");
        }
        vector<Item> mixed=installed;
        auto makePackage=[&](string name,int type,bool encrypted=false){
            unsigned char hdr[0x20c0]={};
            hdr[0]=hdr[1]=32;hdr[8]=hdr[12]=hdr[24]=1;hdr[32]=128;
            hdr[16]=sizeof(tmd)%256;hdr[17]=sizeof(tmd)/256;
            tmd[0x140+79]=type;tmd[0x140+157]=type;tmd[0x140+0x9c4+15]=1;tmd[0x140+0x9c4+7]=encrypted;
            std::ofstream out(name+".CIA",std::ios::binary);
            out.write((char*)hdr,sizeof hdr);out.write((char*)tmd,sizeof tmd);out.write((char*)hdr,64);
            mixed.push_back({name+".CIA",name,"SD 1  /  "+name+".CIA"});
        };
        makePackage("Sample",0);makePackage("Package B",14);makePackage("Package C",140);
        makePackage("Package D",14,true);makePackage("Unsupported",42);makePackage("Package F",0);
        auto titleTree=fs::canonical(".")/"title-sample";
        fs::create_directories(titleTree/"00040000");
        fs::copy(root/"00123400",titleTree/"00040000/00123400",fs::copy_options::recursive);
        auto match=InstallInfo::read("Sample.CIA",titleTree);
        assert(match.current==0 && match.kind==InstallInfo::Base);
        Catalog shelf(mixed);
        assert(shelf.playable==1 && shelf.visible.size()==1 && !shelf.package());
        shelf.history["fav."+shelf.keys[1]]="1";shelf.history["run."+shelf.keys[1]]="1";
        assert(shelf.homebrew.empty());
        for(int tab:{1,2,3}) {shelf.filter(tab);assert(shelf.empty());}
        shelf.filter(0);shelf.query="PACKAGE";shelf.filter(0);assert(shelf.empty());
        shelf.tap(495,44);
        assert(shelf.installing() && shelf.visible.size()==6 && shelf.query.empty());
        assert(shelf.details[0].kind==InstallInfo::Base && shelf.details[1].kind==InstallInfo::Update);
        assert(shelf.details[2].kind==InstallInfo::AddOn && shelf.details[3].encrypted);
        assert(shelf.details[4].kind==InstallInfo::Unknown);
        shelf.details[0]=match;
        capture(shelf,"install");
        shelf.key(Key::RIGHT);assert(shelf.cursor==5);
        shelf.key(Key::LEFT);assert(!shelf.cursor);
        shelf.key(Key::Y);shelf.key(Key::SELECT);shelf.key(Key::X);
        assert(!shelf.searching && !shelf.editing && !shelf.launch);
        shelf.key(Key::B);shelf.key(Key::X);shelf.tap(320,28);
        assert(shelf.calFocus);
        input_absinfo sample[2]{};
        for(auto& axis:sample){axis.minimum=-1800;axis.maximum=1800;}
        sample[1].value=1450;shelf.preview.sample(sample);
        capture(shelf,"stick");
        shelf.key(Key::DOWN);assert(!shelf.calFocus && shelf.prefs.row==peel::stickRow);
        shelf.key(Key::UP);shelf.key(Key::A);assert(shelf.tools.cal.active);
        shelf.key(Key::B);assert(shelf.editing && !shelf.tools.open);
        Feedback toHub(shelf);
        shelf.tap(570,29);assert(shelf.hub && toHub.after(shelf)==peel::Cue::Move);
        for(auto key:{Key::RIGHT,Key::DOWN,Key::LEFT,Key::UP}) {
            Feedback step(shelf);
            shelf.key(key);
            assert(step.after(shelf)==peel::Cue::Move);
        }
        using H=Catalog::Hub;
        assert(shelf.tile==H::Installer);
        shelf.key(Key::DOWN);assert(shelf.tile==H::Details);
        shelf.key(Key::RIGHT);assert(shelf.tile==H::Cheats);
        shelf.key(Key::RIGHT);assert(shelf.tile==H::Saves);
        shelf.key(Key::UP);assert(shelf.tile==H::Console);
        shelf.key(Key::LEFT);assert(shelf.tile==H::Diagnostics);
        shelf.key(Key::LEFT);
        for(int j=0;j<H::Count;++j) {
            int x=H::left+j%H::cols*H::pitch,y=H::top+j/H::cols*H::step;
            assert(H::hit(x,y)==j && H::hit(x+H::width-1,y+H::height-1)==j);
            assert(H::hit(x+H::width,y)==-1 && H::hit(x,y+H::height)==-1);
        }
        assert(H::hit(530,258)==-1 && H::hit(100,80)==-1);
        assert(shelf.tile==H::Installer);
        Feedback idle(shelf);
        shelf.tap(220,145);
        assert(idle.after(shelf)==peel::Cue::Silent);
        Feedback leaveTab(shelf);
        shelf.key(Key::L);
        assert(leaveTab.after(shelf)==peel::Cue::Move);
        Feedback enterTab(shelf);
        shelf.key(Key::R);
        assert(enterTab.after(shelf)==peel::Cue::Move);
        Feedback installCue(shelf);
        capture(shelf,"hub");
        shelf.tap(58,136);assert(!shelf.editing && shelf.installing());
        assert(installCue.after(shelf)==peel::Cue::Select);
        puts("PASS Manage feedback for tabs, four directions, touch, inactive gaps and install");
        shelf.key(Key::R);assert(shelf.tab==0 && shelf.visible.size()==1);
        puts("PASS separated CIA shelf, TMD types, duplicate display, paging, hybrid settings and management");
        tmd[0x140+0x4c+7]=0xff;
        std::ofstream(folder/"00000001.tmd",std::ios::binary).write((char*)tmd,sizeof tmd);
        installed.clear();installedGames(installed,root);assert(installed.empty());
        std::ofstream("Vault.3dsx",std::ios::binary)<<"test";
        vector<Item> demo={{"Vault.3dsx","Vault","SD 1  /  Vault.3dsx"}};
        Catalog x(demo);
        auto wait=[&] {
            while(x.tools.busy()) {
                pollfd e{x.tools.fd,POLLIN,0};
                assert(poll(&e,1,10000)>0);
                x.tools.drain();
            }
        };
        assert(x.prefs.index(peel::stickRow,true)==2);
        x.key(Key::MENU);x.key(Key::UP);
        assert(x.tools.open && x.tools.page==0);
        x.key(Key::X);assert(x.tools.stats);capture(x,"stats");
        x.tap(270,430);assert(!x.tools.stats);
        x.key(Key::A);x.key(Key::B);assert(!x.tools.armed && !LibraryTools::preset(x.prefs));
        x.key(Key::A);x.key(Key::A);assert(LibraryTools::preset(x.prefs));
        x.prefs.local=true;x.prefs.row=0;x.prefs.change(1);
        x.key(Key::A);x.key(Key::A);
        assert(!LibraryTools::preset(x.prefs) && x.prefs.index(0,true)==2);
        x.key(Key::DOWN);x.key(Key::A);x.key(Key::A);
        assert(x.prefs.index(peel::stickRow,true)==0);
        // Reach the cheat editor through the third row, using a disposable Title ID.
        std::ofstream("Test.cxi",std::ios::binary).write((char*)ncch,sizeof ncch);
        Item game{"Test.cxi","Test","SD 1  /  Test.cxi"};
        auto prior=x.tools;
        x.tools.show(&game,x.slots);wait();
        assert(x.tools.id=="0004000000123400" && x.tools.canCheat());
        assert(x.tools.release.empty() && !x.tools.regionMask);
        {
            // The release region comes from the product code. The SMDH lock stays a separate value.
            uint8_t cxi[512];
            memcpy(cxi,ncch,sizeof cxi);
            memcpy(cxi+0x150,"CTR-P-ABCE",10);
            std::ofstream("Region.cxi",std::ios::binary).write((char*)cxi,sizeof cxi);
            assert(banana::readProductCode("Region.cxi")=="CTR-P-ABCE");
            // A cartridge image holds the same header in its first partition.
            vector<uint8_t> cci(0x400);
            memcpy(cci.data()+0x100,"NCSD",4);
            cci[0x120]=1;cci[0x124]=1;
            memcpy(cci.data()+0x200,cxi,sizeof cxi);
            std::ofstream("Region.cci",std::ios::binary).write((char*)cci.data(),cci.size());
            assert(banana::readProductCode("Region.cci")=="CTR-P-ABCE");
            assert(banana::read3dsProgramId("Region.cci")==0x0004000000123400ULL);
            uint64_t program=0;
            assert(banana::readProductCode("Region.cci",&program)=="CTR-P-ABCE" && program==0x0004000000123400ULL);
            {
                // Only Luigi's Mansion 2 starts with half-scale targets on, whatever its region.
                peel::Preferences pick;
                pick.prepare("Region.cci");assert(!pick.gameHalf && !pick.index(peel::halfRow,true));
                memcpy(cci.data()+0x350,"CTR-P-AGGK",10);
                std::ofstream("Mansion.cci",std::ios::binary).write((char*)cci.data(),cci.size());
                pick.prepare("Mansion.cci");
                assert(pick.gameHalf && pick.shared.titleId=="0004000000123400");
                assert(pick.index(peel::halfRow,true)==1 && !pick.index(peel::halfRow,false));
                pick.game[peel::options[peel::halfRow].key]="off";assert(!pick.index(peel::halfRow,true));
                {
                    // The slider only starts on with MaliSX2, and an own choice still wins.
                    auto luigi=pick;
                    luigi.local=true;
                    assert(luigi.preset.size()==1 && !luigi.index(DISPLAY_SLIDER,true) && !luigi.gameDefault(DISPLAY_SLIDER));
                    luigi.global["peel_vulkan_driver"]="malisx2";
                    luigi.global["peel_renderer"]="opengl";
                    assert(!luigi.index(DISPLAY_SLIDER,true) && !luigi.gameDefault(DISPLAY_SLIDER));
                    luigi.game["peel_renderer"]="vulkan";
                    assert(luigi.index(DISPLAY_SLIDER,true) && luigi.gameDefault(DISPLAY_SLIDER) && !luigi.index(DISPLAY_SLIDER,false));
                    luigi.game["peel_3d_slider"]="off";assert(!luigi.index(DISPLAY_SLIDER,true));
                    luigi.game.erase("peel_3d_slider");
                    luigi.game["peel_vulkan_driver"]="arm";assert(!luigi.index(DISPLAY_SLIDER,true));
                }
                {
                    // A driver to start with changes nothing on OpenGL, which stays the default, and an own choice wins.
                    for(const char* name:{"CTR-P-BFGK","CTR-P-BFGE","CTR-P-A2BA"}) {
                        auto fast=pick;
                        fast.preset=peel::presetFor(name,0);fast.local=true;
                        assert(!fast.index(peel::rendererRow,true) && !fast.usesMaliSX2());
                        fast.game["peel_renderer"]="vulkan";
                        assert(fast.usesMaliSX2() && fast.gameDefault(DISPLAY_VK_DRIVER) && !fast.index(DISPLAY_VK_DRIVER,false));
                        fast.global["peel_vulkan_driver"]="arm";assert(fast.usesMaliSX2());
                        fast.game["peel_vulkan_driver"]="arm";assert(!fast.usesMaliSX2());
                    }
                    for(const char* name:{"","CTR-P-A2AA","CTR-P-BFGKX","KTR-P-BFGK"})assert(peel::presetFor(name,0).empty());
                }
                pick.preset={{"peel_3d_slider","on"}};
                assert(pick.index(DISPLAY_SLIDER,true) && !pick.index(DISPLAY_SLIDER,false) && !pick.index(DISPLAY_TIMING,true));
                pick.local=true;assert(pick.gameDefault(DISPLAY_SLIDER) && pick.value(DISPLAY_SLIDER,peel::EN).rfind("Game default",0)==0);
                pick.global["peel_3d_slider"]="off";assert(pick.index(DISPLAY_SLIDER,true));
                pick.game["peel_3d_slider"]="off";assert(!pick.index(DISPLAY_SLIDER,true));
                assert(pick.value(DISPLAY_SLIDER,peel::EN)=="Off");
                assert(peel::presetRead(peel::presetText(pick.preset).c_str())==pick.preset && peel::presetRead(nullptr).empty());
                pick.global.clear();pick.local=false;
                pick.prepare({});assert(!pick.gameHalf && pick.preset.empty());
                fs::remove("Mansion.cci");
            }
            {
                peel::Preferences pick;
                auto image=cci;
                uint64_t target=0x000400000011C500ULL;
                memcpy(image.data()+0x318,&target,sizeof target);
                std::ofstream("Renamed.cci",std::ios::binary).write((char*)image.data(),image.size());
                pick.prepare("Renamed.cci");
                assert(pick.gameLookahead && pick.index(DISPLAY_LOOKAHEAD,true) && !pick.index(DISPLAY_LOOKAHEAD,false));
                pick.global["peel_shader_lookahead"]="off";
                assert(!pick.index(DISPLAY_LOOKAHEAD,true));
                pick.game["peel_shader_lookahead"]="on";
                assert(pick.index(DISPLAY_LOOKAHEAD,true));
                pick.game.clear();pick.global.clear();
                pick.prepare("Region.cci");
                assert(!pick.gameLookahead && !pick.index(DISPLAY_LOOKAHEAD,true));
                pick.prepare({});
                assert(!pick.gameLookahead);
                target=0x0004000000153200ULL;
                memcpy(image.data()+0x318,&target,sizeof target);
                std::ofstream("Renamed.cci",std::ios::binary).write((char*)image.data(),image.size());
                pick.prepare("Renamed.cci");
                pick.local=true;
                assert(pick.gameDefault(peel::gpuRow) && !pick.index(peel::gpuRow,true));
                assert(pick.index(peel::gpuRow,false));
                pick.system["peel_gpu_gs"]="on";
                assert(!pick.gameDefault(peel::gpuRow) && pick.index(peel::gpuRow,true));
                pick.global["peel_gpu_gs"]="off";
                assert(!pick.index(peel::gpuRow,true));
                pick.game["peel_gpu_gs"]="on";
                assert(pick.index(peel::gpuRow,true));
                pick.game.clear();pick.global.clear();pick.system.clear();
                pick.prepare("Region.cci");
                assert(!pick.gameCpuGeometry && pick.index(peel::gpuRow,true));
                fs::remove("Renamed.cci");
            }
            // Space padding is trimmed like NUL padding.
            memset(cxi+0x15a,' ',6);
            std::ofstream("Region.cxi",std::ios::binary).write((char*)cxi,sizeof cxi);
            assert(banana::readProductCode("Region.cxi")=="CTR-P-ABCE");
            program=1;
            assert(banana::readProductCode("Vault.3dsx",&program).empty() && !program);
            cxi[0x153]=0x01;
            std::ofstream("Region.cxi",std::ios::binary).write((char*)cxi,sizeof cxi);
            assert(banana::readProductCode("Region.cxi").empty() && banana::readProductCode("Vault.3dsx").empty());
            {
                // The Homebrew shelf lists .3dsx files and headers that only homebrew uses.
                using T=LibraryTools;
                const uint64_t retail=0x0004000000123400ULL;
                for(auto c:{"CTR-P-ABCE","KTR-N-ABCJ","CTR-N-AB1D","CTR-M-ABCE","CTR-U-ABCE","000-0-0000","CTR-P-ABC","MYAPP",""})assert(!T::homebrewCode(c,retail));
                for(auto c:{"CTR-P-CTAP","CTR-H-ABCD"})assert(T::homebrewCode(c,retail));
                assert(T::homebrewCode("CTR-P-ABCE",0x000400000FF3FF00ULL) && !T::homebrewCode("CTR-P-ABCE",0x000400000F7FFF00ULL));
                assert(!T::homebrewCode("",0));
                auto write=[&](const char* name,const char* code){
                    memcpy(cxi+0x150,code,10);std::ofstream(name,std::ios::binary).write((char*)cxi,sizeof cxi);
                };
                write("HbRetail.cxi","CTR-P-ABCE");write("HbApp.cxi","CTR-P-CTAP");
                std::ofstream("HbBroken.cci")<<"short";
                vector<Item> set={{"HbApp.cxi","App","SD 1  /  HbApp.cxi"},{"HbBroken.cci","Broken","SD 1  /  HbBroken.cci"},
                    {"HbRetail.cxi","Retail","SD 1  /  HbRetail.cxi"},{"Vault.3dsx","Vault","SD 1  /  Vault.3dsx"}};
                Catalog hb(set);
                assert(hb.visible.size()==4 && hb.homebrew.empty());
                hb.tap(Catalog::tabLeft+3*Catalog::tabStep+5,44);
                assert(hb.tab==Catalog::homebrews && hb.visible.size()==2 && hb.visible[0]==0 && hb.visible[1]==3);
                capture(hb,"homebrew");
                hb.favorite();assert(hb.star(0) && hb.visible.size()==2);hb.favorite();
                hb.key(Key::R);assert(hb.installing());hb.key(Key::L);assert(hb.tab==Catalog::homebrews);
                hb.key(Key::L);assert(hb.tab==2 && hb.empty());
                hb.restore(Catalog::homebrews,hb.keys[3],"");assert(hb.tab==Catalog::homebrews && hb.index()==3);
                hb.tap(551,44);assert(hb.installing());hb.tap(95,44);assert(hb.tab==0 && hb.visible.size()==4);
                auto keep=x.tools;
                for(int i:{0,2,3}) {x.tools.show(&set[i],x.slots);wait();assert(x.tools.homebrew==(i!=2));if(!i)capture(x,"homebrew-info");}
                x.tools=keep;
                vector<Item> none={set[2]};
                Catalog empty(none);empty.filter(Catalog::homebrews);assert(empty.empty());capture(empty,"homebrew-empty");
                // A user file with the same filename is still a normal homebrew title.
                vector<Item> mixed={{"roms/3ds/probe.3dsx","My probe","SD 1  /  probe.3dsx"},inputTest(language("ko"))};
                Catalog library(mixed);
                assert(library.playable==1 && library.packages==0 && library.visible==vector<int>{0});
                capture(library,"all-user");
                library.history["run."+library.keys[1]]="9";
                library.history["fav."+library.keys[1]]="1";
                for(int tab:{1,2}) {library.filter(tab);assert(library.empty());}
                library.filter(Catalog::homebrews);
                assert(library.visible.size()==2 && !library.star(1));
                library.select(1);
                assert(library.builtIn());
                capture(library,"homebrew-user");
                library.query="My probe";library.filter(Catalog::homebrews);
                assert(library.visible==vector<int>{0});
                library.query="화면";library.filter(Catalog::homebrews);
                assert(library.visible.size()==1 && library.builtIn());
                library.query.clear();library.filter(Catalog::homebrews);
                auto previous=library.history;
                library.favorite();library.markLaunch();assert(previous==library.history);
                library.manage();assert(!library.tools.canTrash());library.tools.open=false;
                library.restore(Catalog::homebrews,library.keys[1],"");
                assert(library.builtIn());library.key(Key::A);assert(library.launch);
                vector<Item> builtinOnly={mixed.back()};
                Catalog blank(builtinOnly);
                assert(blank.tab==0 && blank.empty() && !blank.playable);
                capture(blank,"all-empty");
                blank.key(Key::A);
                assert(!blank.launch && blank.tab==Catalog::homebrews && blank.builtIn());
                capture(blank,"homebrew-test");
                blank.tap(380,376);assert(blank.launch);
                vector<Item> installer={{"test.cia","Test","SD 1  /  test.cia"},mixed.back()};
                Catalog ciaOnly(installer);
                assert(ciaOnly.installing() && ciaOnly.packages==1 && ciaOnly.visible.size()==1);
                for(auto f:{"HbApp.cxi","HbBroken.cci","HbRetail.cxi"})fs::remove(f);
                puts("PASS Homebrew shelf: file types, product codes, Title ID range, touch, restore, details and empty state");
            }
            auto app="0004000000123400";
            for(auto c:std::initializer_list<std::pair<const char*,const char*>>{
                    {"CTR-P-ABCE","US"},{"KTR-N-ABCJ","JP"},{"CTR-P-ABCP","EU"},{"CTR-N-AB1D","EU"},
                    {"CTR-P-ABCU","AU"},{"CTR-P-ABCK","KR"},{"CTR-P-ABCC","CN"},{"CTR-P-ABCW","TW"},
                    {"CTR-P-ABCA","ALL"},{"CTR-P-ABCQ",""},{"CTR-P-CTAP",""},{"CTR-P-ABC",""},
                    {"CTR-P-ABCEX",""},{"CTR-M-ABCE",""},{"ctr-p-abce",""},{"CTR-P-AB-E",""},{"",""}})
                assert(LibraryTools::releaseRegion(c.first,app)==c.second);
            assert(LibraryTools::releaseRegion("CTR-N-ABCE","0004000200123400")=="US");
            for(auto title:{"","0004008C00123400","0004000E00123400","0000000000000000"})
                assert(LibraryTools::releaseRegion("CTR-P-ABCE",title).empty());
            assert(LibraryTools::regionFree(0x7fffffff) && LibraryTools::regionFree(0x7f) && !LibraryTools::regionFree(0x3f));
            assert(LibraryTools::regions(0x0c)=="EU/AU" && LibraryTools::regions(0)=="—");
            for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
                auto l=language(lang);
                View v(width,width*3/4,l.lang);
                int size=17;
                assert(v.fitLine(View::regionName(l),size,253,false).width<=v.px(253));
                for(auto value:{View::regionText(l,"",0x3f),View::regionText(l,"ALL",0x7e),
                                View::regionText(l,"ALL",0x3f),View::regionText(l,"ALL",0x7fffffff),
                                View::regionText(l,"",0x7fffffff),View::regionText(l,"US",0x7fffffff)}) {
                    size=18;
                    assert(v.fitLine(value,size,305,false).width<=v.px(305));
                }
            }
            assert(View::regionText(language("en"),"US",0x7fffffff)=="US · Region Free");
            assert(View::regionText(language("en"),"US",0x03)=="US · JP/US");
            assert(View::regionText(language("en"),"",0)=="Unknown · —");
            x.tools.release="US";x.tools.regionMask=0x7fffffff;
            capture(x,"region");
            x.tools.release.clear();x.tools.regionMask=0;
        }
        x.key(Key::DOWN);
        x.key(Key::DOWN); x.key(Key::A);wait();
        assert(x.tools.cheatList() && !x.tools.cheatTotal && !x.tools.cheatPath.empty());
        auto codeFile=fs::path(x.tools.cheatPath);
        assert(codeFile.filename()=="0004000000123400.txt");
        x.tap(205,440);assert(x.tools.entry.open);
        x.tap(45,122);x.key(Key::START);assert(!x.tools.entry.review);
        x.key(Key::X);x.key(Key::Y);x.key(Key::A);x.key(Key::Y);
        for(int i=0;i<32;i++)x.tap(39+73*(i%8),130+88*((i/8)%2));
        x.key(Key::L);x.key(Key::X);x.key(Key::A);x.key(Key::R);
        assert(x.tools.entry.code.size()==32 && x.tools.entry.name=="A");
        capture(x,"cheat");
        x.tap(460,444);assert(x.tools.entry.review && !fs::exists(codeFile));
        x.key(Key::A);wait();
        assert(!x.tools.entry.open && x.tools.cheatTotal==1 && !x.tools.cheatEnabled && x.tools.entries[0].lines==2);
        x.key(Key::X);x.key(Key::A);x.key(Key::B);x.key(Key::A);
        assert(!x.tools.entry.open && x.tools.cheatTotal==1);
        puts("PASS touch and gamepad cheat entry, edit, save disabled and discard");
        x.key(Key::B);
        {
            std::ofstream codes(codeFile);
            for(auto title:{"Wide view","Extra lives","Skip intro","Custom colors","Night mode"})
                codes<<"["<<title<<"]\n00000000 00000000\n";
        }
        x.tap(100,230);wait();
        assert(x.tools.cheatRows()==4 && x.tools.cheatTotal==5 && !x.tools.cheatEnabled);
        x.key(Key::A);wait();
        assert(x.tools.cheatEnabled==1 && x.tools.entries[0].enabled);
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
            auto l=language(lang);
            View v(width,width*3/4,l.lang);
            auto actual=x.tools.cheatPath;
            x.tools.cheatPath=actual.substr(actual.find("/data/peel/save/"));
            v.render(l,x);
            x.tools.cheatPath=actual;
            if(width==640) for(int s=0;s<2;++s) {
                std::ofstream f("cheats"+string(lang)+std::to_string(s)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[s].data()),640*480*4);
            }
        }
        x.tap(578,38);wait();
        assert(x.tools.offset==4 && x.tools.cheatRows()==1);
        x.tap(118,110);wait();assert(x.tools.cheatEnabled==2);
        x.key(Key::Y);x.key(Key::B);assert(!x.tools.armed && x.tools.cheatEnabled==2);
        x.key(Key::Y);x.key(Key::Y);wait();assert(!x.tools.cheatEnabled);
        x.key(Key::DOWN);wait();assert(x.tools.offset==0 && x.tools.row==0);
        std::ofstream(codeFile,std::ios::app)<<"*external edit\n";
        x.key(Key::A);wait();assert(x.tools.reason=="changed");
        x.key(Key::B);assert(x.tools.page==0);
        x.tools=prior;
        puts("PASS per-title cheat selection, pagination, touch, cancel, all off, stale file guard");
        if(!fs::exists("cheats-fixture.db")) puts("SKIP built-in cheats: no fixture DB (cheats/tools/fixtures/mini.db)");
        else {
            // Built-in tab (#51) with the invented fixture DB. Title 0004000000123400 has 7 entries.
            namespace C=peel::cheats;
            fs::copy_file("cheats-fixture.db","runtime/cheats.db",fs::copy_options::overwrite_existing);
            fs::remove(codeFile);
            auto& t=x.tools;
            auto text=[&](const fs::path& f){std::ifstream in(f,std::ios::binary);std::stringstream b;b<<in.rdbuf();return b.str();};
            auto shot=[&](const string& name){capture(x,"cheat-"+name+"-");};
            assert(x.prefs.changeGlobal("peel_builtin_cheats","") && x.prefs.changeGlobal("peel_cheat_notice",""));
            // Hub entry: one child, cheat-open, and the Built-in tab when there are no user cheats.
            t.show(&game,x.slots,3);
            assert(t.busy() && t.job=="cheat-open");
            wait();
            assert(t.job=="cheat-open" && t.dbPresent && t.dbTab && t.dbCount==7 && !t.myCount && t.notice.empty());
            assert(t.dbVer=="20261219.1" && t.dbShown==7 && t.dbTotal==7 && t.dbRowsShown()==4 && !t.dbEnabled);
            assert(t.dbRows[0].id=="1093144d" && t.dbRows[0].status=="V" && t.dbRows[1].ver=="1.1" && t.dbRows[1].flag('b'));
            assert((t.dbCats==vector<string>{"all","money","health","items","move","keys","other"}));
            assert(t.dbInstalled=="-" && t.dbUpdate=="-" && t.dbRows[1].warn=="3" && t.dbRows[2].status=="R");
            shot("db");
            // Manage -> Cheats also starts exactly one child.
            t.show(&game,x.slots);wait();
            x.key(Key::DOWN);x.key(Key::DOWN);x.key(Key::A);
            assert(t.busy() && t.job=="cheat-open");wait();assert(t.dbTab && t.job=="cheat-open");
            // The first A arms with the risk notice, B cancels, the second A turns the cheat on.
            x.key(Key::A);assert(t.armed && t.armedFor=="1093144d" && !t.busy());
            shot("armed");
            x.key(Key::B);assert(!t.armed && t.dbList());
            x.key(Key::A);x.key(Key::A);assert(t.busy());wait();
            assert(t.dbEnabled==1 && t.dbRows[0].enabled && t.notice=="ok" && x.prefs.cheatNotice());
            assert(text(codeFile).rfind("*peel-db begin 20261219.1 1\n[Max money]\n*peel-db id=1093144d\n*citra_enabled\n",0)==0);
            // Acknowledged: warn 3 does not ask. Reported rows ask every time.
            x.key(Key::DOWN);x.key(Key::A);assert(t.busy());wait();assert(t.dbEnabled==2);
            x.key(Key::DOWN);x.key(Key::A);assert(t.armed && t.armedFor=="b44100e3" && !t.busy());
            shot("reported");
            // Y-armed and A-armed never confirm each other.
            x.key(Key::Y);assert(!t.armed);
            x.key(Key::Y);assert(t.armed && t.armedFor=="all-off");
            shot("alloff");
            x.key(Key::A);assert(!t.armed && !t.busy() && t.dbEnabled==2);
            x.key(Key::Y);x.key(Key::Y);wait();
            assert(!t.dbEnabled && !fs::exists(codeFile) && fs::exists(C::stateDir/"0004000000123400.state"));
            // Paging, then an update-title cheat without an installed update (warn 2) asks first.
            x.key(Key::RIGHT);wait();assert(t.offset==4 && t.dbRowsShown()==3 && !t.row);
            assert(t.dbRows[1].id=="0e608fab" && t.dbRows[1].warn=="2");
            x.key(Key::DOWN);x.key(Key::A);assert(t.armed && !t.busy());
            shot("warn");
            x.key(Key::A);wait();assert(t.dbEnabled==1 && t.dbRows[1].enabled);
            x.key(Key::A);wait();assert(!t.dbEnabled);
            x.key(Key::UP);x.key(Key::UP);wait();assert(t.offset==0 && t.row==3);
            // L/R switch tabs, the header halves pick one, the side boxes page.
            x.key(Key::L);wait();assert(!t.dbTab && t.job=="cheats" && !t.cheatTotal);
            x.key(Key::DOWN);assert(x.cheatTab=="my");
            shot("my");
            x.key(Key::R);wait();assert(t.dbTab && !t.offset && !t.row);
            x.key(Key::DOWN);assert(x.cheatTab=="db" && t.row==1);
            // The tab is remembered at once, also while its list loads and when B follows.
            x.key(Key::L);assert(t.busy() && x.cheatTab=="my");wait();
            x.key(Key::B);assert(t.page==0 && x.cheatTab=="my");
            x.key(Key::A);assert(t.job=="cheat-open");wait();assert(t.cheatList() && !t.dbTab);
            x.key(Key::R);assert(x.cheatTab=="db");wait();assert(t.dbTab);
            x.tap(200,40);wait();assert(!t.dbTab);
            x.tap(430,40);wait();assert(t.dbTab);
            x.tap(578,38);wait();assert(t.dbTab && t.offset==4);
            x.tap(40,38);wait();assert(t.dbTab && t.offset==0);
            // SELECT and the filter line cycle the categories with hits; the x mark clears.
            x.key(Key::SELECT);wait();assert(t.dbCat=="money" && t.dbShown==1 && t.dbRows[0].id=="1093144d");
            shot("category");
            x.tap(300,380);wait();assert(t.dbCat=="health" && t.dbShown==2);
            for(auto c:{"items","move","keys","other","all"}) {x.key(Key::SELECT);wait();assert(t.dbCat==c);}
            assert(t.dbShown==7);
            x.key(Key::SELECT);wait();assert(t.dbCat=="money");
            x.tap(590,380);wait();assert(t.dbCat=="all" && t.dbShown==7);
            // Search keyboard: the alphabet comes from dbkeys, there is no space key, START applies.
            x.key(Key::X);assert(t.busy() && t.job=="dbkeys");wait();
            assert(t.dbSearching && t.dbSearch.alphabet==U"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
            t.dbSearch.cursor=7;x.key(Key::A);
            x.tap(25+6*65+10,146+58+10);
            assert(t.draft=="HP" && t.dbQuery.empty());
            shot("search");
            x.key(Key::START);wait();assert(!t.dbSearching && t.dbQuery=="HP" && t.dbShown==2);
            shot("filtered");
            x.key(Key::X);assert(t.dbSearching && t.draft=="HP" && !t.busy());
            x.key(Key::B);assert(!t.dbSearching && t.dbQuery=="HP");
            x.key(Key::X);x.key(Key::Y);assert(t.draft.empty());
            x.key(Key::START);wait();assert(t.dbQuery.empty() && t.dbShown==7);
            {
                // C++ TitleSearch::normalize equals manage.search_key.
                const vector<string> samples={"Max money v1.1","\xef\xbc\xa6ull\xe3\x80\x80width","\xec\xb2\xb4\xeb\xa0\xa5 99",
                    "a-b_c!?","\xe9\x87\x91\xe9\x92\xb1 x2","\xc3\x9c" "ber","(L+R) Moon jump","\t tab\x7f"};
                {std::ofstream f("normalize.txt",std::ios::binary);for(auto& s:samples)f<<s<<"\n";}
                std::ofstream("normalize.py")<<"import sys\nsys.path.insert(0,'.')\nimport manage\n"
                    "for l in open('normalize.txt',encoding='utf-8').read().split('\\n')[:-1]:\n"
                    "    sys.stdout.buffer.write(manage.search_key(l).encode()+b'\\n')\n";
                FILE* p=popen("/usr/bin/python3 normalize.py","r");
                assert(p);
                for(auto& s:samples) {
                    char line[256]{};
                    assert(fgets(line,sizeof line,p));
                    string py=line;py.pop_back();
                    assert(py==TitleSearch::utf8(TitleSearch::normalize(s)));
                }
                assert(!pclose(p));
            }
            // Master switch: START flips peel_builtin_cheats. Off shows no rows and ignores actions.
            x.key(Key::START);
            assert(!x.prefs.builtinCheats() && peel::read(x.prefs.defaults).at("peel_builtin_cheats")=="off");
            shot("off");
            x.key(Key::A);x.key(Key::SELECT);x.key(Key::X);x.key(Key::Y);
            assert(!t.busy() && !t.armed && !t.dbSearching);
            x.key(Key::L);wait();assert(!t.dbTab);
            x.key(Key::R);wait();assert(t.dbTab);
            x.tap(300,230);assert(x.prefs.builtinCheats() && !peel::read(x.prefs.defaults).count("peel_builtin_cheats"));
            // A same-code My cheat: row flag m, refused with inmine, the list stays usable.
            std::ofstream(codeFile)<<"[Mine]\n*citra_enabled\n00100000 0098967F\n";
            t.show(&game,x.slots,3);wait();assert(!t.dbTab && t.myCount==1 && t.cheatTotal==1);
            t.show(&game,x.slots,3,"db");wait();assert(t.dbTab && t.dbRows[0].flag('m'));
            x.key(Key::A);wait();
            assert(t.notice=="error" && t.reason=="inmine" && t.dbUsable() && t.dbRowsShown()==4);
            shot("inmine");
            x.key(Key::DOWN);assert(t.notice.empty() && t.row==1);
            fs::remove(codeFile);
            // A code changed under an enabled ID: row flag c until the row is viewed again.
            std::ofstream(C::stateDir/"0004000000123400.state")<<"peel-cheat-state 1\ndb 20261219.1\nblock -\non 714b32f6 00000000\n";
            t.show(&game,x.slots,3,"db");wait();
            assert(t.dbChanged==1 && t.dbEnabled==1 && t.dbRows[1].flag('c') && t.dbRows[1].enabled);
            shot("changed");
            x.key(Key::DOWN);assert(t.busy() && t.job=="dbcheat-ack");wait();
            assert(!t.dbRows[1].flag('c') && !t.dbChanged && t.dbEnabled==1 && t.notice.empty());
            x.key(Key::A);wait();assert(!t.dbEnabled);
            // The row selected when a list loads counts as viewed too.
            std::ofstream(C::stateDir/"0004000000123400.state")<<"peel-cheat-state 1\ndb 20261219.1\nblock -\non 1093144d 00000000\n";
            t.show(&game,x.slots,3,"db");wait();
            assert(t.job=="dbcheat-ack" && !t.dbChanged && !t.dbRows[0].flag('c') && t.dbEnabled==1 && t.notice.empty());
            x.key(Key::A);wait();assert(!t.dbEnabled);
            // A change that takes over an edit made outside Peel says so once (S30) and clears the err mark.
            std::ofstream(codeFile)<<"*peel-db begin 20261219.1 1\n[Odd]\n*peel-db id=0000abcd\n*citra_enabled\n00000001 00000001\n*peel-db end\n";
            std::ofstream(C::stateDir/"0004000000123400.err")<<"sync-error limit 2026-12-19\n";
            t.show(&game,x.slots,3,"db");wait();assert(t.errMarker && !t.adoptedNote);
            x.key(Key::A);wait();assert(t.adoptedNote && !t.errMarker && t.dbEnabled==1);
            assert(text(codeFile).rfind("[Odd]\n*citra_enabled\n00000001 00000001\n*peel-db begin ",0)==0);
            shot("adopted");
            x.key(Key::A);wait();assert(!t.adoptedNote && !t.dbEnabled);
            fs::remove(codeFile);
            // Installed update v5216, mapped to 1.5 by the fixture's tmdmap.
            auto tmdPath=fs::path("data/peel/save/Azahar/sdmc/Nintendo 3DS")/string(32,'0')/string(32,'0')/"title/0004000e/00123400/content/00000000.tmd";
            fs::create_directories(tmdPath.parent_path());
            {
                vector<uint8_t> tmd(0x140+0x9c4+48);
                tmd[1]=1;tmd[3]=4;
                const uint8_t tid[]={0,4,0,0x0e,0,0x12,0x34,0};
                memcpy(tmd.data()+0x18c,tid,8);
                tmd[0x140+0x9c]=5216>>8;tmd[0x140+0x9d]=5216&255;tmd[0x140+0x9f]=1;
                std::ofstream(tmdPath,std::ios::binary).write((char*)tmd.data(),tmd.size());
            }
            t.show(&game,x.slots,3,"db");wait();
            assert(t.dbUpdate=="5216" && t.dbInstalled=="1.5" && t.dbRows[1].warn=="1" && t.dbRows[2].warn=="0");
            x.key(Key::DOWN);
            x.tools.release="ALL";
            shot("version");
            x.tools.release.clear();
            for(int width:{640,1024}) {
                // Nothing between the ID, enabled count and detail card on the top screen.
                View v(width,width*3/4,peel::KO);
                v.render(language("ko"),x);
                for(auto band:{std::pair<int,int>{144,150},{192,198}})
                    for(int y=v.px(band.first)+1;y<v.px(band.second)-1;++y)
                        for(int i=0;i<width;++i) assert(v.panels[0][y*width+i]==v.ui(ink));
            }
            fs::remove(tmdPath);
            // .err marker: details row 2 and both tabs, with the switch on and off.
            std::ofstream(C::stateDir/"0004000000123400.err")<<"sync-error managed 2026-12-19\n";
            t.show(&game,x.slots,3,"db");wait();assert(t.errMarker && t.cheatErr=="managed" && t.dbTab);
            shot("err");
            x.key(Key::START);assert(!x.prefs.builtinCheats());
            shot("err-off");
            x.key(Key::START);assert(x.prefs.builtinCheats());
            x.key(Key::L);wait();assert(!t.dbTab);
            shot("err-my");
            x.key(Key::B);assert(t.page==0 && t.errMarker);
            shot("err-details");
            fs::remove(C::stateDir/"0004000000123400.err");
            // A corrupt DB: the Built-in tab shows S25, My cheats still work.
            std::ofstream("runtime/cheats.db",std::ios::binary)<<"PEELCHT1 broken";
            t.show(&game,x.slots,3,"db");wait();
            assert(t.dbPresent && t.dbTab && t.dbVer=="-" && t.notice=="error" && t.reason=="db");
            shot("dberror");
            x.key(Key::A);x.key(Key::SELECT);assert(!t.busy());
            x.key(Key::L);wait();assert(!t.dbTab && t.notice.empty());
            // No DB: one tab, L/R page as before.
            fs::remove("runtime/cheats.db");
            t.show(&game,x.slots,3,"db");wait();assert(!t.dbPresent && !t.dbTab && t.notice.empty());
            // Every new string fits its place in all four languages at both widths.
            for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
                auto l=language(lang);
                View v(width,width*3/4,l.lang);
                auto fits=[&](const string& s,int size,int w) {
                    int n=size;
                    if(v.fitLine(s,n,w,false).width>v.px(w)) {fprintf(stderr,"too wide %s %d: %s\n",lang,width,s.c_str());assert(false);}
                };
                auto g=[&](peel::Text s){return string(s.get(l.lang));};
                for(auto tab:{C::builtinTab,C::myTab}) fits(g(tab)+"   1024/1024",18,200);
                fits(g(C::header),17,585);
                fits(g(C::notice),16,596);fits(g(C::confirm),20,564);
                for(auto s:{C::community,C::backup,C::needsUpdate,C::reportedText,C::versionUnknown,C::sameCode,
                            C::keyCombo,C::anyVersion,C::adopted})
                    fits(g(s),16,564);
                fits(C::fill(g(C::madeFor),{"1.10","1.10"})+" · "+g(C::keyCombo),16,564);
                fits(C::fill(g(C::madeForUpdate),{"1.10","65535"}),16,564);
                fits(C::fill(g(C::forVersion),{"1.10"})+" · "+g(C::keyCombo),16,564);
                fits(C::fill(g(C::gone),{"64"}),16,564);fits(C::fill(g(C::changed),{"64"}),16,564);
                for(auto s:{C::unverified,C::verified,C::reported})
                    fits(g(s),17,173);
                for(auto code:C::codes) fits(C::categoryName(code,l.lang),17,198);
                fits("ID 3f9a01c2",15,184);
                for(auto s:{C::noEntries,C::noMatches,C::unavailable,C::attention,C::switchName}) fits(g(s),20,564);
                fits(g(C::switchHelp),16,570);fits(g(C::switchedOff),22,570);
                for(auto s:{C::limit,C::inMine,C::pressAgain,C::keysBuiltin,C::keysMine,C::adopted}) fits(g(s),17,596);
                fits(C::fill(g(C::database),{"20261219.10","4096"}),15,330);
                fits(C::fill(g(C::gone),{"64"}),15,260);fits(g(C::switchOn),15,260);fits(g(C::switchOff),15,260);
                for(auto code:C::codes)
                    fits(C::fill(g(C::searching),{"ABCDEFGHIJKLMNOP"})+"  ·  "+C::fill(g(C::category),{C::categoryName(code,l.lang)}),15,500);
                fits(g(C::attention),17,206);fits(g(C::attention),18,590);
                fits(g(C::hubDetail),18,596);fits(g(C::detailsHint),17,596);
                fits(g(C::search),16,76);fits(g(C::placeholder),21,398);fits(g(C::nameKeys)+"     8 / 8",16,420);
                fits("64 / 4096  ·  "+C::fill(g(C::update),{"65535"})+" (v1.10)",18,305);
                fits("0004000000123400 · "+string(l.lang==peel::EN?"All regions":"전 지역"),18,305);
            }
            assert(x.prefs.changeGlobal("peel_cheat_notice",""));
            puts("PASS built-in cheat tabs, armed toggles, paging, categories, search, master switch, err marker, DB errors");
            // Launch hook with a stubbed spawn.
            vector<vector<string>> calls;
            auto stub=[&](const vector<string>& a){calls.push_back(a);return 0;};
            const string tid="0004000000ABCD00";
            auto own=fs::path("data/peel/save/Azahar/cheats")/(tid+".txt");
            assert(!C::syncBeforeLaunch(tid,true,false,stub) && calls.empty());
            std::ofstream(own)<<"[Mine]\n00000000 00000000\n";
            C::syncBeforeLaunch(tid,true,false,stub);assert(calls.empty());
            std::ofstream(own,std::ios::app)<<"*peel-db begin 20261219.1 0\n*peel-db end\n";
            C::syncBeforeLaunch("0004000000abcd00",true,false,stub);
            assert(calls.size()==1 && (calls[0]==vector<string>{"cheat-sync",tid,"on","0","-","-"}));
            fs::remove(own);
            std::ofstream(C::stateDir/(tid+".state"))<<"peel-cheat-state 1\n";
            C::syncBeforeLaunch(tid,false,false,stub);assert(calls.size()==2 && calls[1][2]=="off");
            C::syncBeforeLaunch(tid,true,true,stub);assert(calls.size()==3 && calls[2][2]=="off");
            C::syncBeforeLaunch(tid,true,false,stub);assert(calls.size()==4 && calls[3][2]=="on");
            C::syncBeforeLaunch("0000000000000000",true,false,stub);C::syncBeforeLaunch("12",true,false,stub);
            assert(calls.size()==4);
            // A failing or slow sync returns and the launch goes on.
            assert(C::syncBeforeLaunch(tid,true,false,[](const vector<string>&){return -2;})==-2);
            assert(text(C::stateDir/(tid+".err")).rfind("sync-error timeout 20",0)==0);
            fs::remove(C::stateDir/(tid+".err"));
            assert(C::runManage({"cheat-sync",tid,"on","0","-","-"},0)==-2);
            assert(C::syncBeforeLaunch(tid,true,false)==1);  // no DB here: "error db"
            fs::remove(C::stateDir/(tid+".state"));fs::remove(C::stateDir/(tid+".err"));
            puts("PASS launch hook: state or marker trigger, retry and switch off, failures never block");
            x.tools=prior;
        }

        x.key(Key::R);wait();
        assert(x.tools.slot==1 && x.tools.page==1 && !x.tools.present && x.tools.notice.empty());
        x.key(Key::DOWN);x.key(Key::A);assert(!x.tools.armed);
        auto stateFile=fs::path(x.slots.item[0].path);
        std::ofstream(stateFile)<<"save";
        x.key(Key::UP);x.key(Key::RIGHT);wait();x.key(Key::LEFT);wait();
        assert(x.tools.present);
        x.key(Key::UP);x.key(Key::A);x.key(Key::B);
        assert(!x.tools.armed && fs::exists(stateFile));
        x.key(Key::A);x.key(Key::A);wait();
        assert(!fs::exists(stateFile) && x.tools.notice=="ok");
        x.key(Key::UP);x.key(Key::A);x.key(Key::A);wait();
        assert(fs::exists(stateFile) && x.tools.present);
        x.key(Key::X);wait();
        assert(x.tools.page==5 && x.tools.archiveCount==1 && x.tools.archiveBytes==4);
        x.key(Key::RIGHT);wait();assert(x.tools.archiveIndex==0);
        x.key(Key::DOWN);x.key(Key::A);assert(x.tools.armed);
        x.key(Key::B);assert(!x.tools.armed);
        x.key(Key::B);wait();assert(x.tools.page==1);
        x.tap(570,35);assert(x.tools.page==2);
        x.key(Key::A);wait();assert(x.tools.notice=="exported" && x.tools.qr.size()>=441);
        assert(!x.tools.finding.empty());
        for(int w:{640,1024}) {
            View v(w,w*3/4,words.lang);
            v.render(words,x);
            for(int s=0;s<2;++s) {
                std::ofstream f("qr"+std::to_string(w)+"-"+std::to_string(s)+".rgb",std::ios::binary);
                f.write(reinterpret_cast<char*>(v.panels[s].data()),w*w*3);
            }
        }
        x.key(Key::B);assert(x.tools.open && !x.tools.showingReport());
        x.tools.finding="memory";
        assert(x.tools.showingReport() && x.tools.qr.empty());
        for(auto lang:{"ko","en","zh-cn","zh-hant"}) {
            auto label=language(lang);
            View v(640,480,label.lang);
            v.render(label,x);
        }
        x.tap(430,440);assert(!x.tools.showingReport() && x.tools.open);
        x.tap(240,230);assert(x.tools.armed && !x.tools.busy());
        x.tap(500,445);wait();assert(x.tools.notice=="dsp-new" && !x.tools.restart);
        x.key(Key::A);x.key(Key::A);wait();assert(x.tools.notice=="dsp-ready");
        x.key(Key::DOWN);x.key(Key::A);
        auto &cal=x.tools.cal;
        assert(cal.active && !cal.connected);
        x.key(Key::A);assert(!cal.measuring);
        input_absinfo pair[2]{};
        for(auto &axis:pair) {axis.minimum=-1800;axis.maximum=1800;}
        auto moveStick=[&](int a,int b){pair[0].value=a;pair[1].value=b;cal.sample(pair);};
        moveStick(0,1450);x.key(Key::A);assert(!cal.measuring);
        moveStick(0,-12);x.key(Key::A);assert(cal.measuring);
        moveStick(-1700,0);moveStick(1670,0);moveStick(0,-1750);moveStick(0,620);
        moveStick(0,0);x.key(Key::A);assert(cal.active && !cal.complete());
        moveStick(0,1450);x.key(Key::A);assert(cal.active && cal.complete());
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) {
            auto l=language(lang);
            View v(640,480,l.lang);v.render(l,x);
            std::ofstream screen(string("stick-")+lang+".rgb",std::ios::binary);
            screen.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
        }
        moveStick(0,-12);x.tap(486,440);
        assert(!cal.active && x.tools.notice=="calibrated");
        stick_axis axes[2]={{-1800,1800,0,0,0},{-1800,1800,0,0,0}};
        assert(stick_load(PEEL_STICK_PATH,axes));
        assert(stick_scale(axes[1],1450,0)<27000 && stick_scale(axes[1],1450,1)==32767);
        assert(stick_scale(axes[1],1420,1)==32767 && stick_scale(axes[1],-1750,1)==-32767);
        assert(stick_scale(axes[1],-12,1)==0 && stick_scale(axes[1],720,1)>16000);
        assert(stick_scale(axes[0],-1700,1)==-32767 && stick_scale(axes[0],1670,1)==32767);
        axes[1].min=-32768;assert(!stick_load(PEEL_STICK_PATH,axes));
        x.key(Key::A);moveStick(0,0);assert(cal.saved);
        x.key(Key::A);x.key(Key::B);assert(!cal.active && fs::exists(PEEL_STICK_PATH));
        x.key(Key::A);x.tap(266,445);x.key(Key::B);assert(cal.active && !cal.reset);
        x.key(Key::X);x.key(Key::A);assert(!cal.active && !fs::exists(PEEL_STICK_PATH));
        axes[1].min=-1800;
        std::ofstream(PEEL_STICK_PATH)<<"x = -1800 1800 0 -1650 1650\ny = -1800 1800 0 -1760 0\n";
        assert(!stick_load(PEEL_STICK_PATH,axes));fs::remove(PEEL_STICK_PATH);
        puts("PASS DSP install, calibration, preview, reset, asymmetric travel and range checks");
        x.key(Key::B);x.key(Key::B);x.key(Key::X);x.key(Key::R);x.key(Key::R);
        assert(x.settingsPage()==DISPLAY_INPUT);
        x.key(Key::START);assert(x.tools.open && !x.editing);
        for(int page=0;page<3;++page) {
            for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
                auto l=language(lang);
                View v(width,width*3/4,l.lang);
                v.render(l,x);
                if(width==640) for(int s=0;s<2;++s) {
                    std::ofstream f("tool"+std::to_string(page)+lang+std::to_string(s)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[s].data()),640*480*4);
                }
            }
            x.key(Key::R);wait();
        }
        vector<Item> packs={{"bad.CIA","Bad package","SD 1  /  bad.CIA"}};
        Catalog c(packs);c.key(Key::A);
        assert(c.tools.open && c.tools.package && c.tools.busy() && !c.launch);
        c.key(Key::START);c.key(Key::B);assert(!c.launch && c.tools.open);
        while(c.tools.busy()){
            pollfd e{c.tools.fd,POLLIN,0};
            assert(poll(&e,1,10000)>0);c.tools.drain();
        }
        assert(c.tools.notice=="error");
        c.key(Key::A);c.key(Key::A);assert(!c.launch && !c.tools.armed);
        c.tools.notice.clear();
        c.tools.kind="game";
        for(auto lang:{"en","ko","zh-cn","zh-hant"}) for(int width:{640,1024}) {
            auto l=language(lang);
            View v(width,width*3/4,l.lang);
            for(auto reason:{"encrypted_tmd","encrypted_ncch"}) {
                int size=17;
                auto hint=View::ciaEncryptionHint(l,reason);
                assert(!hint.empty() && v.fitLine(hint,size,596,false).width<=v.px(596));
            }
            c.tools.armed=false;
            c.tools.gate="encrypted_tmd";
            c.key(Key::A);c.key(Key::A);
            assert(!c.tools.armed && !c.tools.busy() && !c.launch);
            v.render(l,c);
            auto tmdPanel=v.panels[1];
            c.tools.gate="encrypted_ncch";
            c.key(Key::A);c.key(Key::A);
            assert(!c.tools.armed && !c.tools.busy() && !c.launch);
            v.render(l,c);
            assert(tmdPanel!=v.panels[1]);
            c.tools.gate="ready";
            for(bool armed:{false,true}) {
                c.tools.armed=armed;
                v.render(l,c);
                if(!armed && width==640) {
                    std::ofstream f("install-"+std::string(lang)+".rgb",std::ios::binary);
                    f.write(reinterpret_cast<char*>(v.panels[1].data()),640*480*4);
                }
            }
        }
        blank.editing=true;blank.prefs.row=blank.prefs.first(3);
        blank.tap(410,444);assert(blank.tools.cal.active && !blank.editing);
        blank.key(Key::B);blank.key(Key::B);
        blank.key(Key::MENU);assert(blank.tools.page==2);
        blank.key(Key::DOWN);blank.key(Key::A);blank.key(Key::A);
        assert(blank.tools.restart && !blank.launch);
        puts("PASS tools, reversible profiles, pointer, saves, diagnostics, reconnect, CIA guard");
    }
    puts("PASS library round trip, per-game isolation, PNG orientation, play totals, card controls");
}
