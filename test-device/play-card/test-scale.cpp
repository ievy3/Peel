// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstdio>
#include "video_core/rasterizer_cache/peel_bottom.h"

using namespace PeelGL;
struct Screen {
    u32 address_left1{},address_left2{},address_right1{},address_right2{},width{},height{};
};
struct Image {
    u32 addr{},width{},height{},stride{},pixel_format{};
    bool is_tiled{},reduced_scale{},half_scale_x{},half_scale_y{};
    Common::ResolutionScale res_scale{};
};

static void targets() {
    BottomTargets b;
    Screen top{1,2,3,4,240,400},bottom{5,6,0,0,240,320};
    assert(b.SetScreens(top,bottom));
    assert(!b.SetScreens(top,bottom));
    Image lo{20,240,320,240,1,true},hi{21,240,400,240,1,true};
    Image dst{5,240,320,240,1},upper{1,240,400,240,1};
    bool changed=false;
    assert(!b.Matches(lo) && !b.Upper3D(hi,true));
    assert(b.Transfer(lo,dst,changed) && changed && b.Matches(lo));
    assert(!b.Transfer(hi,upper,changed));
    assert(!b.Matches(hi) && !b.Upper3D(hi,false) && b.Upper3D(hi,true));
    assert(b.Upper3D(hi,false)); // later UI pass into same 3D surface
    assert(!b.Transfer(lo,upper,changed));
    assert(!b.Matches(lo) && !b.Upper3D(lo,true)); // shared, bottom to top
    assert(b.Transfer(hi,dst,changed));
    assert(!b.Matches(hi) && !b.Upper3D(hi,true)); // shared, top to bottom
    for (int i=0;i<5;i++) b.Tick();
    assert(b.Transfer(lo,dst,changed) && b.Matches(lo));
    bottom.address_left1=1;
    assert(b.SetScreens(top,bottom));
    assert(!b.IsOutput(1) && !b.Matches(lo));
    assert(!b.Transfer(lo,upper,changed) && !b.Upper3D(lo,true));
    lo.half_scale_x=lo.half_scale_y=true;
    ApplyBottomScale(lo,0.75f);
    assert(lo.reduced_scale && !lo.half_scale_x && !lo.half_scale_y);
    ApplyBottomScale(lo,1.f);
    assert(!lo.reduced_scale);
    puts("PASS separate targets, depth persistence, both sharing orders, expiry and alias guard");
}

int main() {
    targets();
    auto& c=dynamicScale;
    uint64_t now=100;
    auto frames=[&](int n,bool pending,unsigned age=17000,bool lower=true,bool upper=true) {
        for (int i=0;i<n;++i) {
            now+=84000;
            if (lower) c.bottom(now);
            c.upperWork=upper;
            c.sample(now,age,pending);
        }
    };
    setenv("PEEL_BOTTOM_SCALE","1.5",1);
    c.begin(0,now,true);
    assert(BottomScale()==1.5f && !c.mode && !c.needsProbe(now));
    c.begin(2,now,true);
    c.bottom(now);
    assert(!c.needsProbe(now)); // startup hold
    now+=4000000;
    assert(!c.needsProbe(now)); // stale bottom
    c.bottom(now);
    assert(c.needsProbe(now));
    frames(12,true);
    c.blocked=true;
    assert(!c.needsProbe(now) && !c.samples && !c.blocked);
    now+=1499999;
    c.bottom(now);
    assert(!c.needsProbe(now));
    assert(c.needsProbe(++now));
    frames(24,true);
    assert(c.level==1 && !c.needsProbe(now));
    now+=8000000;
    assert(c.needsProbe(now));
    frames(24,false,17000,false);
    assert(!c.level && !c.failed);
    puts("PASS no GPU probes during holds, no stale votes, recovery without a lower target");
    c.begin(2,now,false);
    assert(c.status()==16 && BottomScale()==1.5f);
    c.begin(2,now,true);
    assert(BottomScale()==1.f);
    frames(40,true);
    assert(!c.level); // launch grace
    frames(200,true,17000,false,false);
    assert(!c.level); // no independent evidence
    frames(200,false,35000);
    assert(!c.level); // CPU late, GPU done
    for (int i=0;i<150;++i) {
        c.blocked=i%10==0;
        frames(1,true);
    }
    assert(!c.level); // shader delays
    frames(150,true,75000);
    assert(!c.level); // oversized gaps
    frames(55,true);
    assert(c.level==1 && BottomScale()==0.75f && c.changes==1);
    frames(40,true);
    assert(c.level==1); // cooldown
    frames(180,true,18000,true,false);
    assert(c.level==1); // no eligible upper 3D
    frames(50,true);
    assert(c.level==2 && (c.status()&12)==12 && c.changes==2);
    frames(127,false);
    assert(c.level==1);
    frames(132,false);
    assert(!c.level && c.changes==4 && (c.status()>>16)==4 && BottomScale()==1.f);
    c.begin(2,now,true);
    now+=4000000;
    for (int i=0;i<24;i++) frames(1,true,17000,i%3==0,false);
    assert(c.level==0); // eight distinct observations, not 24
    frames(24,true);
    assert(c.level==1);
    assert(!c.needsProbe(now));
    now+=8000000;
    frames(24,false,33333,false);
    assert(c.level==1 && c.recoveryWindow);
    frames(1,true,17000,false);
    frames(23,false,33333,false);
    assert(!c.recoveryWindow && c.level==1);
    frames(24,false,33333,false);
    c.blocked=true;
    assert(!c.needsProbe(now) && !c.recoveryWindow);
    now+=1500000;
    assert(c.needsProbe(now));
    frames(48,false,42000,false);
    assert(c.level==1);
    frames(47,false,33333,false);
    assert(c.level==1);
    frames(1,false,33333,false);
    assert(!c.level);
    puts("PASS distinct bottom draws, interrupted recovery and two clean 30 Hz windows");
    c.begin(1,now,true);
    frames(500,true);
    assert(c.level==1 && c.changes==1);
    c.begin(0,now,true);
    assert(BottomScale()==1.5f);
    // A cap below the internal resolution is the starting point, not a recorded drop.
    setenv("PEEL_BOTTOM_SCALE","0.75",1);
    c.begin(1,now,true);
    now+=4000000;
    c.bottom(now);
    assert(BottomScale()==0.75f && !c.needsProbe(now));
    frames(200,true);
    assert(!c.level && !c.changes && !c.lowerReduced && !c.upperReduced);
    c.begin(2,now,true);
    assert(((c.status()>>8)&255)==0x34 && !(c.status()&(4|8|64|128)));
    c.upperWork=true;
    assert(!c.needsProbe(now)); // warmup does not retain this draw
    now+=4000000;
    assert(!c.needsProbe(now));
    c.upperWork=true;
    assert(c.needsProbe(now));
    frames(15,true,17000,false);
    frames(9,true,17000,false,false);
    assert(!c.level); // insufficient upper work during pressure
    frames(16,true,17000,false);
    frames(8,false,17000,false,false);
    assert(c.topScale()==0.75f && BottomScale()==0.75f && c.level==1);
    assert(c.upperReduced && !c.lowerReduced && c.changes==1);
    assert(!c.needsProbe(now));
    now+=8000000;
    assert(c.needsProbe(now));
    frames(24,false,17000,false,false);
    assert(c.topScale()==1.f && BottomScale()==0.75f && !c.level && c.changes==2);
    setenv("PEEL_BOTTOM_SCALE","1",1);
    c.begin(2,now,true,1.5f);
    frames(1800,true);
    assert(c.topScale()==0.75f && BottomScale()==0.75f && c.changes==4);
    frames(1800,false);
    assert(c.topScale()==1.5f && BottomScale()==1.f && c.changes==8);
    unsetenv("PEEL_BOTTOM_SCALE");
    c.begin(2,now,true);
    frames(200,true,17000,false);
    assert(c.topScale()==0.75f && BottomScale()==1.f && c.changes==1);
    frames(200,false,17000,false,false);
    assert(c.topScale()==1.f && BottomScale()==1.f && !c.level);
    puts("PASS manual bottom limits, separate upper pressure and bounded recovery");
    for (unsigned maximum=4;maximum<=8;++maximum) {
        for (int mode : {1,2}) {
            c.begin(mode,now,true,maximum*0.25f);
            auto verify=[&](unsigned top,unsigned bottom) {
                assert(c.topScale()==top*0.25f && BottomScale()==bottom*0.25f);
                assert(((c.status()>>8)&15)==top && ((c.status()>>12)&15)==bottom);
                assert(bool(c.status()&4)==(bottom<maximum));
                assert(bool(c.status()&8)==(top<maximum));
            };
            const unsigned limit=(maximum-3)*mode;
            for (unsigned step=0;step<=limit;++step) {
                verify(maximum-(mode==2?step/2:0),maximum-(mode==2?(step+1)/2:step));
                auto previous=c.changes;
                for (int frame=0;frame<200 && previous==c.changes;++frame) frames(1,true);
            }
            assert(c.changes==limit);
            frames(1800,false);
            verify(maximum,maximum);
            assert(c.changes==limit*2 && !c.level);
            frames(1800,true,17000,true,false);
            verify(maximum,3); // With no independent upper 3D target, only reduce the bottom.
            frames(1800,false);
            verify(maximum,maximum);
        }
    }
    setenv("PEEL_BOTTOM_SCALE","1.5",1);
    for (float bad : {0.75f,1.1f,2.25f}) {
        c.begin(2,now,true,bad);
        assert(!c.mode && c.failed && BottomScale()==1.5f);
    }
    puts("PASS 1x to 2x ceilings, independent quarter steps, 0.75x floor, live status and recovery");
    puts("PASS fixed fallback, CPU and shader holds, warmup, 1/1 -> 1/.75 -> .75/.75, recovery and lower-only cap");
}
