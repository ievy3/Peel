// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "play-card/advice.h"

// Lines for manage.py's settings card: "s.key=value" for settings that differ
// from Peel's defaults, "r.key=value" for the last clean run with exactly
// these settings. Never include names, paths or mod profile names.
namespace peel::share {
using namespace std;
// Interface, display taste, stick dead zone, fast-forward and logging stay private.
inline bool shareable(const string& key) {
    for (const char* k:{"language","peel_theme","peel_screen_fit","peel_fps","peel_deadzone",
                        "peel_ff_limit","peel_ff_audio","PEEL_GL_METRICS"})
        if (key==k) return false;
    return true;
}
inline string tenths(long long n) { return to_string(n/10)+"."+to_string(n%10); }
inline string card(Preferences& p,const fs::path& rom) {
    p.prepare(rom);
    string out;
    auto add=[&](const string& k,const string& v){out+=(out.empty()?"":"\n")+k+"="+v;};
    for (int i=0;i<int(options.size());++i) {
        const auto& o=options[i];
        if (!shareable(o.key)) continue;
        if (i==modRow) {
            // Only on or off. A profile name is chosen by the user.
            if (!p.shared.profile.empty() && p.shared.profile!=".off") add("s.mods","on");
            continue;
        }
        int v=p.index(i,true);
        if (v!=o.initial) add("s."+o.key,o.choices[v].value);
    }
    auto mode=lab::field(p.game,"peel_dynamic_scale");
    if (mode=="bottom" || mode=="dual") add("s.peel_dynamic_scale",mode);
    // Same baseline rules as the game card's advice: clean exit, 60 s or more,
    // normal speed, no trial pending and the run used the current settings.
    auto d=read(lab::file(p.path));
    auto ctx=lab::context(p,rom);
    if (!lab::scaleMode(p) && !d.count("defect") && lab::pending(d)<0 && !lab::failures(p) &&
        lab::usable(d,"run.",ctx,lab::guideCode(p))) {
        auto n=[&](const char* k){return lab::number(d,string("run.")+k);};
        auto t=n("time");
        add("r.play_seconds",to_string(t/1000000));
        add("r.speed_pct",tenths(n("speed")));
        add("r.fps_avg",tenths(n("fps")));
        add("r.longest_pause_ms",to_string(n("worst")/1000));
        add("r.held_ms_per_min",to_string(lab::perMinute(d,"run.","held")));
        add("r.shader_wait_pct",tenths(n("shader")*1000/t));
    }
    return out;
}
}
