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
    p.page(-1);
    assert(p.row==peel::graphicsRow && p.section()==4);
    p.toggleScope();
    assert(!p.local);
    p.move(1); p.move(1);
    for (int expected : {5,1,2,3,4,0,5}) {
        p.change(1);
        assert(!p.failed);
        peel::graphics::Shared other;
        other.load(dir,0x0004000012345678ULL);
        assert(other.picks[2]==expected);
    }
    std::string config;
    std::getline(std::ifstream(dir/"peel-gles.cfg"),config);
    assert(config=="v1 1 1 5 1 0");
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
    p.page(1);
    assert(p.row==0);
    p.toggleScope(); p.page(1); p.page(1);
    assert(p.row==peel::themeRow+1);
    for (auto cue:{peel::Cue::Move,peel::Cue::Select,peel::Cue::Back,
                   peel::Cue::Saved,peel::Cue::Unavailable}) {
        auto base=peel::synth(cue);
        auto audio=peel::libraryTone(cue);
        assert(!audio.empty() && audio.size()==base.size());
        auto energy=[](const peel::Samples& samples) {
            double sum=0;
            for (auto v:samples) sum+=double(v)*v;
            return sum;
        };
        const double db=10*std::log10(energy(audio)/energy(base));
        if (cue==peel::Cue::Move) assert(std::abs(db-3.0)<0.01);
        else if (cue==peel::Cue::Saved) assert(std::abs(db-5.0)<0.01);
        else assert(audio==base);
        assert(audio.front()==0 && audio.back()==0);
        int peak=0;
        for (auto v:audio) peak=std::max(peak,std::abs(int(v)));
        assert(peak>5000 && peak<16384);
        std::ofstream out(dir/(std::to_string(int(cue))+".pcm"),std::ios::binary);
        out.write(reinterpret_cast<char*>(audio.data()),audio.size()*2);
        printf("Cue %d, %zu ms, peak %d, %+.3f dB\n",int(cue),audio.size()/48,peak,db);
    }
    puts("PASS page navigation, scale IDs, title profiles, reset, synthesis");
}
