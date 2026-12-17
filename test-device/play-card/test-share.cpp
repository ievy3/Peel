// SPDX-License-Identifier: GPL-3.0-or-later
// Host check for the settings card. Run through test-share.sh, which
// redirects /data/ to a temporary directory.
#include <cassert>
#include <cstdio>
#include "share-card.h"

namespace banana {
uint64_t read3dsProgramId(const std::string&) { return 0x0004000000175E00ULL; }
}

using namespace peel;
static bool has(const string& s,const string& line) {
    return ("\n"+s+"\n").find("\n"+line+"\n")!=string::npos;
}
int main(int argc,char** argv) {
    assert(argc==2);
    fs::path rom=argv[1];
    Preferences p;
    p.open(rom.string());
    // Defaults: nothing to share.
    auto c=share::card(p,rom);
    assert(c.find("s.")==string::npos || c.rfind("s.peel_language",0)==0 || c.rfind("s.peel_region",0)==0);
    assert(c.find("r.")==string::npos);

    // Game values that differ from defaults are shared. Private ones are not.
    assert(save(p.path,{{"peel_resolution","1.5"},{"peel_upscaling","sgsr1"},{"peel_theme","light"},
                        {"peel_fps","detail"},{"peel_deadzone","30"},{"peel_ff_limit","4"},
                        {"peel_language","Korean"},{"peel_dynamic_scale","bottom"},{"peel_cpu_clock","100"}}));
    p.open(rom.string());
    c=share::card(p,rom);
    assert(has(c,"s.peel_resolution=1.5"));
    assert(has(c,"s.peel_upscaling=sgsr1"));
    assert(has(c,"s.peel_language=Korean"));
    assert(has(c,"s.peel_dynamic_scale=bottom"));
    assert(c.find("peel_theme")==string::npos && c.find("peel_fps")==string::npos);
    assert(c.find("peel_deadzone")==string::npos && c.find("peel_ff_limit")==string::npos);
    assert(c.find("peel_cpu_clock")==string::npos); // 100% is the default
    assert(c.find("r.")==string::npos);             // dynamic scale has no baseline

    // A clean run with the current settings adds results.
    assert(save(p.path,{{"peel_resolution","1.5"}}));
    p.open(rom.string());
    p.prepare(rom);
    Values run={{"run.context",lab::context(p,rom)},{"run.code",lab::guideCode(p)},{"run.clean","1"},
        {"run.time","600000000"},{"run.quality","0"},{"run.speed","998"},{"run.fps","299"},
        {"run.worst","850000"},{"run.bottom","599"},{"run.bottomtime","600000000"},{"run.samples","400"},
        {"run.thread","500"},{"run.wait","1000"},{"run.shader","6000000"},{"run.held","0"},{"run.bottomheld","0"}};
    assert(save(lab::file(p.path),run));
    c=share::card(p,rom);
    assert(has(c,"s.peel_resolution=1.5"));
    assert(has(c,"r.play_seconds=600"));
    assert(has(c,"r.speed_pct=99.8"));
    assert(has(c,"r.fps_avg=29.9"));
    assert(has(c,"r.longest_pause_ms=850"));
    assert(has(c,"r.held_ms_per_min=0"));
    assert(has(c,"r.shader_wait_pct=1.0"));

    // After a settings change the old run no longer describes the card.
    assert(save(p.path,{{"peel_resolution","2"}}));
    p.open(rom.string());
    c=share::card(p,rom);
    assert(has(c,"s.peel_resolution=2") && c.find("r.")==string::npos);
    printf("%s\nPASS share card\n",c.c_str());
}
