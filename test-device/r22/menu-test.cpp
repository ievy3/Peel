// Run with a disposable directory as argv[1]. Uses no real profiles or ALSA devices.
#include <cassert>
#include <cstdio>
#include <stdexcept>
#include "settings.h"
#include "sound.h"

int main(int argc,char** argv) {
    assert(argc==2);
    namespace fs=std::filesystem;
    auto dir=fs::path(argv[1]);
    assert(fs::create_directory(dir));
    peel::Preferences p;
    p.shared.load(dir,0x0004000e12345678ULL);
    assert(p.shared.titleId=="0004000012345678" && p.shared.profile==".off");
    const int trim=peel::sections[3]-1;
    assert(peel::options[trim].key=="peel_menu_trim" && p.index(trim,true)==1);
    p.global["peel_menu_trim"]="off";
    assert(p.index(trim,true)==0);
    p.game["peel_menu_trim"]="on";
    assert(p.index(trim,true)==1 && p.index(trim,false)==0);
    p.row=p.first(DISPLAY_DETAIL+1);
    assert(p.row==peel::graphicsRow && p.section()==DISPLAY_DETAIL+1);
    p.toggleScope();
    assert(!p.local);
    p.row=p.rowAt(DISPLAY_RENDERER,4);
    assert(p.row==peel::graphicsRow+2);
    for (int expected : {5,1,2,3,4,0,5}) {
        p.change(1);
        assert(!p.failed);
        peel::graphics::Shared other;
        other.load(dir,0x0004000012345678ULL);
        assert(other.picks[2]==expected);
    }
    std::string config;
    std::getline(std::ifstream(dir/"peel-gles.cfg"),config);
    assert(config=="v1 1 1 5 1 0 0");
    const int half=peel::graphicsRow+peel::graphics::Shared::halfScale;
    assert(peel::options[half].key=="AZAHAR_GL_HALF_SCALE_TARGETS" && p.index(half,false)==0);
    p.row=half;
    p.change(1);
    assert(!p.failed);
    p.shared.load(dir,0x0004000012345678ULL);
    assert(p.index(half,false)==1 && p.shared.picks[2]==5);
    p.change(0);
    assert(!p.failed && p.index(half,false)==0);
    std::ofstream(dir/"peel-gles.cfg")<<"v1 1 1 5 1 0\n";
    p.shared.load(dir,0x0004000012345678ULL);
    assert(p.index(half,false)==0 && p.shared.picks[2]==5);
    p.path=dir/"game.conf"; p.game.clear();
    p.toggleScope(); assert(p.local && peel::graphicsOverride(p.game,half)==-1);
    p.change(1);
    assert(!p.failed && p.index(half,true)==1 && !p.index(half,false));
    assert(peel::graphicsOverride(peel::read(p.path),half)==1 && peel::graphicsOverride(peel::read(dir/"other.conf"),half)==-1);
    p.change(1); assert(peel::graphicsOverride(p.game,half)==0);
    p.shared.picks[5]=1;
    assert(!p.index(half,true) && p.index(half,false));
    p.change(0); assert(p.index(half,true)==1 && peel::graphicsOverride(peel::read(p.path),half)==-1);
    // Luigi's Mansion 2 starts with it on. The global value and the game's own choice stay separate.
    for(auto code:{"CTR-P-AGGK","CTR-P-AGGE","CTR-P-AGGP","CTR-P-AGGJ","CTR-N-AGGE"})assert(peel::halfByDefault(code));
    for(auto code:{"","CTR-P-AGGKX","CTR-P-AGXE","TWL-P-AGGE","CTR-P-AGG","CTR-U-BAGG"})assert(!peel::halfByDefault(code));
    p.shared.picks[5]=0; assert(!p.index(half,true) && !p.index(half,false));
    p.gameHalf=true;
    assert(p.index(half,true)==1 && !p.index(half,false) && p.value(half,peel::KO)=="게임 기본값 · 켜기");
    p.change(1); p.change(1); assert(!p.index(half,true) && p.value(half,peel::KO)=="끄기");
    p.change(0); assert(p.index(half,true)==1 && peel::graphicsOverride(peel::read(p.path),half)==-1);
    p.gameHalf=false; p.shared.picks[5]=1;
    p.toggleScope();
    p.shared.load(dir,0x0004000012345678ULL);
    p.row=peel::graphicsRow+2;
    p.change(0);
    assert(p.shared.picks[2]==0);
    p.row=peel::modRow;
    fs::create_directories(p.shared.root+"peel/한국어/romfs");
    p.change(1);
    assert(!p.failed && p.shared.profile=="한국어" && peel::graphics::Read(p.shared.root)=="한국어");
    p.change(0);
    assert(peel::graphics::Read(p.shared.root)==".off");
    p.change(-1);
    assert(peel::graphics::Read(p.shared.root)==".default");
    p.shared.load(dir,0);
    p.change(1);
    assert(p.shared.root.empty() && p.shared.profile.empty());
    p.row=p.first(DISPLAY_COMMON);
    assert(p.row==0);
    p.toggleScope(); p.row=p.first(DISPLAY_SYSTEM);
    assert(p.row==peel::themeRow+1);
    assert(peel::synth(peel::Cue::Silent).empty());
    for (auto cue:{peel::Cue::Move,peel::Cue::Select,peel::Cue::Back,
                   peel::Cue::Saved,peel::Cue::Unavailable}) {
        auto audio=peel::synth(cue);
        assert(!audio.empty() && audio.size()<9600);
        // Equal 200 ms windows include the tail of short navigation clicks.
        double energy=0;
        for(auto sample:audio)energy+=double(sample)*sample;
        const double db=10*std::log10(energy/(9600.0*32768*32768));
        constexpr double target[]={0,-27.0,-16.7,-17.7,-19.8,-23.9};
        assert(std::abs(db-target[int(cue)])<0.5);
        assert(audio.front()==0 && audio.back()==0);
        int peak=0;
        for (auto v:audio) peak=std::max(peak,std::abs(int(v)));
        assert(peak>7500 && peak<26000);
        std::ofstream out(dir/(std::to_string(int(cue))+".pcm"),std::ios::binary);
        out.write(reinterpret_cast<char*>(audio.data()),audio.size()*2);
        printf("Cue %d, %zu ms, peak %d, %+.3f dB\n",int(cue),audio.size()/48,peak,db);
    }
    puts("PASS renderer groups, scale IDs, title profiles, reset, synthesis");
}
