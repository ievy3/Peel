// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_paths.h"
#include "../settings.h"
#include "timing.h"
#include "scale-readout.h"
#include <charconv>
#include <sys/stat.h>

namespace peel::lab {
using namespace std;
inline constexpr int rows[]={0,1,2,5,6,halfRow};
inline string field(const Values& d,const string& key) {
    auto it=d.find(key);
    return it==d.end()?"":it->second;
}
// One tiny, bounded counter per affected title. A normal session clears it.
inline int failures(const Preferences& p) {
    if(p.path.empty())return 0;
    try {
        auto s=field(read(fs::path(p.path).replace_extension(".health")),"failures");
        return s=="2"?2:s=="1"?1:0;
    }catch(...){return 0;}
}
inline void countExit(const Preferences& p,bool clean) {
    if(p.path.empty())return;
    int old=failures(p),n=clean?0:min(2,old+1);
    if(old!=n)save(fs::path(p.path).replace_extension(".health"),{{"failures",to_string(n)}});
}
inline constexpr Text modeTitles[]={
    {"Fixed","고정 배율","固定","固定"},
    {"Bottom only","하단만 자동","仅下屏自动","僅下螢幕自動"},
    {"Both screens","두 화면 자동","双屏自动","雙螢幕自動"}
};
inline bool scaleReady(const Preferences& p) {
    return p.index(0,true)>=1; // 0.75x is already the minimum.
}
// Store quarter-step floors separately from the shared graphics choices.
// A title can raise the bottom floor above the shared bottom cap in Auto.
inline constexpr int minimumCount=4, defaultTopMinimum=1, defaultBottomMinimum=0;
inline constexpr Text topMinimumLabel{"Top minimum","상단 최소 배율","上屏最低倍率","上螢幕最低倍率"};
inline constexpr Text bottomMinimumLabel{"Bottom minimum","하단 최소 배율","下屏最低倍率","下螢幕最低倍率"};
inline int minimumIndex(const string& value,int fallback) {
    for (int i=0;i<minimumCount;++i)
        if (options[0].choices[i].value==value) return i;
    return fallback;
}
inline int topMinimum(const Preferences& p) {
    return minimumIndex(field(p.game,"peel_top_min"),defaultTopMinimum);
}
inline int bottomMinimum(const Preferences& p) {
    return minimumIndex(field(p.game,"peel_bottom_min"),defaultBottomMinimum);
}
inline bool changeMinimum(Preferences& p,int step,bool bottom) {
    if (read(p.path)!=p.game) return false;
    auto next=p.game;
    const auto key=bottom?"peel_bottom_min":"peel_top_min";
    const int current=bottom?bottomMinimum(p):topMinimum(p);
    const int i=(current+step+minimumCount)%minimumCount;
    if (i==(bottom?defaultBottomMinimum:defaultTopMinimum)) next.erase(key);
    else next[key]=options[0].choices[i].value;
    if (!save(p.path,next)) return false;
    p.game.swap(next);
    return true;
}
inline int autoCeiling(const Preferences& p,bool bottom) {
    const int limit=p.index(0,true);
    if (bottom) {
        const int row=graphicsRow+2;
        const auto& value=options[row].choices[p.index(row,false)].value;
        const int floor=p.index(rendererRow,true)?0:std::min(limit,bottomMinimum(p));
        for (int i=0;i<limit;++i)
            if (options[0].choices[i].value==value) return std::max(floor,i);
    }
    return limit;
}
inline int scaleMode(const Preferences& p) {
    auto mode=field(p.game,"peel_dynamic_scale");
    return mode=="bottom"?1:mode=="dual"?2:0;
}
inline bool setScale(Preferences& p,int mode) {
    if (mode<0 || mode>2 || (mode && !scaleReady(p)) || read(p.path)!=p.game) return false;
    auto next=p.game;
    if (!mode) next.erase("peel_dynamic_scale");
    else next["peel_dynamic_scale"]=mode==1?"bottom":"dual";
    if (!save(p.path,next)) return false;
    p.game.swap(next);
    return true;
}
inline long long number(const Values& d,const string& key) {
    auto s=field(d,key);
    long long value=0;
    auto res=from_chars(s.data(),s.data()+s.size(),value);
    return res.ec==errc{} && res.ptr==s.data()+s.size() && value>=0 && value<10000000000000LL?value:-1;
}
inline fs::path file(fs::path path) { return path.replace_extension(".lab"); }
inline bool valid(const string& code,bool raw=false) {
    if (code.size()!=size(rows)) return false;
    for (size_t i=0;i<size(rows);++i) {
        if (raw && code[i]=='-') continue;
        if (code[i]<'0' || size_t(code[i]-'0')>=options[rows[i]].choices.size()) return false;
    }
    return true;
}
inline string snapshot(const Preferences& p,bool raw=false) {
    string code;
    for (int i:rows)
        code+=raw && !p.game.count(options[i].key)?'-':char('0'+p.index(i,true));
    return code;
}
inline bool setProfile(Preferences& p,const string& code) {
    if (!valid(code,true) || read(p.path)!=p.game) return false;
    auto next=p.game;
    // A manual A/B application takes over the single-step undo control.
    next.erase("advice.learned");
    for(int i:{0,2,6})next.erase("advice.prev."+to_string(i));
    next.erase("advice.key");next.erase("advice.old");next.erase("advice.applied");
    for (size_t i=0;i<size(rows);++i) {
        const auto& opt=options[rows[i]];
        if (code[i]=='-') next.erase(opt.key);
        else next[opt.key]=opt.choices[code[i]-'0'].value;
    }
    if (!save(p.path,next)) return false;
    p.game.swap(next);
    return true;
}

// Cheap launch identity. Include all non-test controls and the actual bundled files.
// Avoid hashing a multi-GB game each time the card is opened.
inline string context(const Preferences& p,const fs::path& rom,bool learning=false) {
    uint64_t h=14695981039346656037ULL;
    auto add=[&](const string& s) {
        for (unsigned char c:s) h=(h^c)*1099511628211ULL;
        h=(h^255)*1099511628211ULL;
    };
    auto stamp=[&](const fs::path& path) {
        struct stat st{};
        if (stat(path.c_str(),&st)!=0) { add("missing"); return false; }
        add(to_string(st.st_size)); add(to_string(st.st_mtim.tv_sec)); add(to_string(st.st_mtim.tv_nsec));
        add(to_string(st.st_ctim.tv_sec)); add(to_string(st.st_ctim.tv_nsec));
        return true;
    };
    if (!stamp(rom) || !stamp("runtime/azahar_libretro.so") || !stamp("runtime/peel")) return {};
    add(learning?"learning-v1":"dual-v1");
    if(learning) {
        ifstream in("/etc/banana/board");
        string board;
        if(in>>board)add(board);
    }
    stamp("run-peel");
    stamp("runtime/menutrim");
    stamp("runtime/core-options.cfg");
    stamp(PEEL_LEGACY_ROOT "/core-options.cfg");
    stamp(PEEL_DATA_ROOT "/core-options.cfg");
    stamp("/data/banana/peel-per-game-accmul.conf");
    error_code ec;
    vector<string> files;
    for (fs::directory_iterator it("runtime/mesa",ec),end; !ec && it!=end; it.increment(ec))
        files.push_back(it->path().string());
    if (ec || files.empty()) return {};
    sort(files.begin(),files.end());
    for (auto& path:files) { add(path); stamp(path); }
    for (int i=0;i<modRow;++i) if (i!=themeRow && !(learning && i==3) && find(begin(rows),end(rows),i)==end(rows))
        add(to_string(p.index(i,true)));
    // Measurements on another renderer never mix. OpenGL keeps the records of earlier versions.
    if(p.index(rendererRow,true)) { add("vulkan"); stamp("runtime/azahar_vulkan_libretro.so"); }
    if(p.index(rendererRow,true) && p.index(DISPLAY_VK_DRIVER,true)) { add("malisx2"); stamp("runtime/vulkan/malisx2/lib/libvulkan_malisx2.so"); }
    // Preserve existing comparison histories when both effects are disabled.
    if (p.index(FILTER_MODE,true) || p.index(FILTER_COLOR,true)) {
        add("lcd");
        for (int i=FILTER_MODE;i<FILTER_END;++i) add(to_string(p.index(i,true)));
    }
    if (!p.index(rendererRow,true) && p.index(DISPLAY_VERT,true))
        add("vert+"+to_string(p.index(DISPLAY_VERT,true)));
    if (!p.index(rendererRow,true) && p.index(8,true) && p.index(DISPLAY_LOOKAHEAD,true))
        add("skip-lookahead");
    if(p.index(DISPLAY_SCALING,true))add("nearest-output");
    if(p.index(DISPLAY_LATENCY,true))add("short-audio-queue");
    if(p.index(DISPLAY_SLIDER,true))add("3d-slider");
    if(p.index(DISPLAY_TIMING,true))add("gpu-timing");
    add(p.shared.profile);
    auto plugin=field(p.game,"peel_3gx");
    if(!plugin.empty()) {
        add(plugin);
        if(graphics::SafeName(plugin) && !p.shared.titleId.empty()) {
            auto base=fs::path(p.shared.root).parent_path().parent_path().parent_path().parent_path();
            stamp(base/"sdmc/luma/plugins"/p.shared.titleId/plugin);
        }
    }
    if(p.game.count("peel_shared_font"))add(field(p.game,"peel_shared_font"));
    for (auto key:{"peel_gpu_overlap","peel_fs_hoist","peel_vs_uniforms","peel_keep_attachments",
                   "peel_vertex_cache","peel_straight_jumps"})
        for (auto values:{&p.system,&p.global,&p.game}) add(field(*values,key));
    return to_string(h);
}
inline void put(Values& d,string key,long long n) {
    if (n>=0) d[key]=to_string(n); else d.erase(key);
}
inline void eraseGroup(Values& d,const string& prefix) {
    for (auto i=d.lower_bound(prefix);i!=d.end() && i->first.compare(0,prefix.size(),prefix)==0;)
        i=d.erase(i);
}
inline void record(Values& d,string prefix,const intervals& s,double hz) {
    if (!s.gaps || !s.us) return;
    put(d,prefix+"time",s.us);
    put(d,prefix+"held",s.held);
    put(d,prefix+"worst",s.worst);
    put(d,prefix+"count",s.holds);
    put(d,prefix+"fps",s.gaps*10000000ULL/s.us);
    if (hz>1 && hz<1000 && s.frames<1000000000)
        put(d,prefix+"speed",(long long)(s.frames*1e9/s.us/hz+0.5));
}
inline void panelRecord(Values& d,string prefix,const panel_sample& s) {
    if(s.us && s.gaps) {
        put(d,prefix+"bottom",s.gaps*10000000ULL/s.us);
        put(d,prefix+"bottomheld",s.held);
    }
    if(s.inputs) {
        put(d,prefix+"inputs",s.inputs);
        put(d,prefix+"latency",s.lag_us/s.inputs);
    }
    if(s.cpu_plus_one)put(d,prefix+"cpu",s.cpu_plus_one-1);
    if(s.gpu_plus_one)put(d,prefix+"gpu",s.gpu_plus_one-1);
    if(s.core_samples) {
        put(d,prefix+"shader",s.shader_us);
        if(s.checks && s.reused<=s.checks)put(d,prefix+"reuse",1000*s.reused/s.checks);
    }
    if(s.render_samples) {
        put(d,prefix+"wait",s.wait_us);
        put(d,prefix+"scaled",s.scaled);
        put(d,prefix+"quality",s.defects);
    }
}
inline bool complete(const Values& d,string prefix) {
    auto get=[&](const char* k){return number(d,prefix+k);};
    auto t=get("time"),held=get("held"),worst=get("worst"),count=get("count");
    return t>=180000000 && t<=181000000 && worst>0 && worst<=t && count>=0 &&
           held>=count*100000 && held<=t && (count?worst>=100000 && held>=worst:!held && worst<100000) &&
           get("fps")>0 && get("fps")<=2400 && get("speed")>0 && get("speed")<=1200;
}
inline int slot(const Values& d,const string& current) {
    if (!valid(current) || field(d,"A")==field(d,"B")) return -1;
    return field(d,"A")==current?0:field(d,"B")==current?1:-1;
}
inline int pending(const Values& d) {
    return complete(d,"test.")?slot(d,field(d,"test.code")):-1;
}
inline string sample(int side,int i) { return string(side?"b.":"a.")+to_string(i)+"."; }
inline int countRuns(const Values& d,int side) {
    int i=0;
    while (i<3 && complete(d,sample(side,i))) ++i;
    return i;
}
inline void copyRun(Values& d,const string& dest,const string& src) {
    eraseGroup(d,dest);
    for(auto k:{"time","held","worst","count","fps","speed","bottom","bottomheld","latency","inputs","cpu","gpu","wait","reuse","quality","shader","scaled"}) {
        auto it=d.find(src+k);
        if(it!=d.end()) d[dest+k]=it->second;
    }
}
inline long long median(const Values& d,int side,string key) {
    if (countRuns(d,side)<3) return -1;
    long long a[3];
    for (int i=0;i<3;++i) a[i]=number(d,sample(side,i)+key);
    if (*min_element(begin(a),end(a))<0) return -1;
    sort(begin(a),end(a));
    return a[1];
}
enum Decision { NEED_PAIR, CHANGED, DEFECT, REVIEW, MORE, SMALL, REGRESSION, RECOMMEND, INCOMPLETE, LOWER, NO_SCALE_DATA };
inline Decision decision(const Values& d,const string& ctx) {
    if (!valid(field(d,"A")) || !valid(field(d,"B")) || field(d,"A")==field(d,"B")) return NEED_PAIR;
    if (ctx.empty() || ctx!=field(d,"context")) return CHANGED;
    if (d.count("defect")) return DEFECT;
    if (pending(d)>=0) return REVIEW;
    auto a=median(d,0,"held"), b=median(d,1,"held");
    if (a<0 || b<0) return MORE;
    for (int side:{0,1}) for(int i=0;i<3;++i) {
        auto prefix=sample(side,i);
        if (number(d,prefix+"quality")==1) return DEFECT;
        if (number(d,prefix+"bottom")<=0 || number(d,prefix+"bottomheld")<0) return INCOMPLETE;
    }
    // A switch alone is not evidence that this scene used smaller targets.
    // Only require these counters when the tested profiles change that switch.
    auto first=field(d,"A"), second=field(d,"B");
    if (first.back()!=second.back()) {
        for(int side:{0,1}) for(int i=0;i<3;++i) {
            auto prefix=sample(side,i);
            auto scaled=number(d,prefix+"scaled");
            bool on=(side?second:first).back()=='1';
            if (number(d,prefix+"quality")!=0 || scaled<0 || (scaled>0)!=on)
                return NO_SCALE_DATA;
        }
    }
    if (!a || b*10>a*7) return SMALL;
    if (median(d,1,"bottom")<median(d,0,"bottom") ||
        median(d,1,"bottomheld")>median(d,0,"bottomheld")) return LOWER;
    for (auto k:{"fps","speed"}) if (median(d,1,k)<median(d,0,k)) return REGRESSION;
    if (median(d,1,"worst")>median(d,0,"worst")) return REGRESSION;
    return RECOMMEND;
}
} // namespace peel::lab
