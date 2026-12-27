// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstdio>
#include "video_core/rasterizer_cache/peel_bottom.h"
#include "video_core/rasterizer_cache/surface_scale.h"
#include "video_core/renderer_vulkan/peel_vk_scale.h"

struct Queue {
    uint64_t next{1}, completed{}, polls{};
    void Refresh() { ++polls; }
    uint64_t CurrentTick() const { return next; }
    bool IsFree(uint64_t tick) const { assert(tick && tick < next); return tick <= completed; }
};

// A complete 1x lower image can coexist with a valid 1.5x copy at the
// same address. The exact lower match must survive a buffer rotation.
static void fixedBottom() {
    using namespace PeelGL;
    struct Screen {
        u32 address_left1,address_left2,address_right1,address_right2,width,height;
    };
    struct Image {
        u32 addr,width,height,stride,pixel_format;
        bool is_tiled,reduced_scale{},half_scale_x{},half_scale_y{};
        Common::ResolutionScale res_scale{};
    };
    BottomTargets targets;
    Screen top{1,2,0,0,240,400},lower{3,4,0,0,240,320};
    Image src{5,240,320,240,1,true},dst{3,240,320,240,1,false};
    bool changed=false;
    targets.SetScreens(top,lower,true);
    assert(targets.Transfer(src,dst,changed));
    lower.address_left1=6;
    targets.SetScreens(top,lower,true);
    for(auto query : {src,dst}) {
        auto native=query, enlarged=query;
        ApplyBottomScale(native,1.f);
        ApplyBottomScale(enlarged,1.5f);
        assert(targets.ExactLower(query,native,1.f));
        assert(!targets.ExactLower(query,enlarged,1.f));
        native.height+=8;
        assert(!targets.ExactLower(query,native,1.f));
    }
    top.address_left1=dst.addr;
    targets.SetScreens(top,lower,true);
    assert(!targets.LowerOutput(dst));
    puts("PASS Vulkan fixed lower selection, rotation, partial images and shared outputs");
}

int main() {
    using namespace PeelGL;
    using namespace std::chrono;
    fixedBottom();
    unsetenv("PEEL_BOTTOM_SCALE");
    setenv("PEEL_TOP_MIN","0.75",1);
    const int mode = RequestedScaleMode();
    auto& ctl = dynamicScale;
    Queue queue;
    PeelVK::ScaleProbe probe;
    float maximum = 1.f;
    uint64_t now = 1000;
    probe.update(ctl, now, true, queue, maximum);
    assert(ctl.mode == mode);
    auto run = [&](int frames, int gpu, bool lower, bool upper, int interval = 17000) {
        for (int i = 0; i < frames; ++i) {
            ctl.lowerWork = lower;
            ctl.upperWork |= upper;
            now += interval;
            ++queue.next;
            if (gpu >= 0) {
                probe.record(microseconds(gpu));
            } else {
                probe.record(std::nullopt);
                if (gpu == -1) queue.completed = queue.next - 1;
            }
            auto old = ctl.level;
            probe.update(ctl, now, true, queue, maximum);
            assert(ctl.transition == (old != ctl.level));
            ctl.transition = false; // Consumed by RasterizerCache::TickFrame.
        }
    };
    run(600, 17000, false, false);
    assert(ctl.level == 0); // Neither screen has a verified target.
    run(600, 3000, true, true, 36000);
    assert(ctl.level == 0); // CPU-bound.
    run(600, 17000, true, true, 85000);
    assert(ctl.level == 0); // Suspended or a long stall.
    for (int i = 0; i < 60; ++i) {
        ctl.blocked = true;
        run(12, 17000, true, true);
    }
    assert(ctl.level == 0);
    run(400, 17000, true, true);
    if (!mode) {
        assert(!ctl.level && !ctl.status() && !queue.polls);
        puts("PASS Vulkan fixed scale, no GPU probes");
        return 0;
    }
    assert(ctl.level == 1 && ctl.changes == 1 && BottomScale() == 0.75f);
    VideoCore::SurfaceScale reduced{Common::ResolutionScale{}, false, false, true};
    assert(reduced.X(240) == 180 && reduced.Y(320) == 240 && reduced.Y(400) == 300);
    run(800, 17000, true, false);
    assert(ctl.level == 1); // No depth-tested upper target.
    run(800, 17000, true, true);
    assert(ctl.level == unsigned(mode) && (ctl.status() & 12) == (mode == 2 ? 12 : 4));
    run(1500, 4000, true, true);
    assert(!ctl.level && ctl.changes == 2u * mode && BottomScale() == 1.f && !queue.polls);
    run(1500, -2, true, true); // No timestamps and a pending GPU submission.
    assert(ctl.level == unsigned(mode) && queue.polls);
    run(1500, -1, true, true); // Completed submissions restore native size.
    assert(!ctl.level && ctl.changes == 4u * mode);
    run(1500, 17000, true, true);
    assert(ctl.level == unsigned(mode));
    probe.update(ctl, now + 17000, false, queue);
    assert(!ctl.level && ctl.failed && ctl.transition && !ctl.mode && (ctl.status() & 16));
    for (unsigned q=5;q<=8;++q) {
        maximum=q*0.25f;
        probe={};
        ctl={};
        queue={};
        probe.update(ctl, now, true, queue, maximum);
        assert(ctl.topScale()==maximum && BottomScale()==maximum);
        run(7500,17000,true,true);
        assert(ctl.changes==(q-3)*mode && BottomScale()==0.75f);
        assert(ctl.topScale()==(mode==2?0.75f:maximum));
        run(7500,4000,true,true);
        assert(ctl.changes==2*(q-3)*mode && ctl.topScale()==maximum && BottomScale()==maximum);
    }
    for (const char* cap : {"0.75", "0", "2"}) {
        setenv("PEEL_BOTTOM_SCALE", cap, 1);
        maximum=1.f;
        probe={};
        queue={};
        probe.update(ctl, now, true, queue, maximum);
        float low=std::string_view(cap)=="0.75" ? 0.75f : 1.f;
        assert(BottomScale()==low && !ctl.level && !ctl.changes);
        run(600, 17000, false, true);
        assert(ctl.topScale()==(mode==2 ? 0.75f : 1.f) && BottomScale()==low);
        assert(!ctl.lowerReduced && ctl.upperReduced==(mode==2));
        run(1000, 3000, false, false);
        assert(!ctl.level && ctl.topScale()==1.f && BottomScale()==low);
        run(1000, -2, false, true);
        assert(ctl.topScale()==(mode==2 ? 0.75f : 1.f) && BottomScale()==low);
        run(1000, -1, false, false);
        assert(!ctl.level && ctl.topScale()==1.f && BottomScale()==low);
    }
    setenv("PEEL_BOTTOM_SCALE","0.75",1);
    for (const auto& [value,minimum] : {std::pair{"",4u},{"0.75",3u},{"1",4u},{"1.25",5u},{"1.5",6u},{"invalid",4u}}) {
        if (*value) setenv("PEEL_TOP_MIN",value,1);
        else unsetenv("PEEL_TOP_MIN");
        for (unsigned q : {4u,5u,8u}) {
            maximum=q*0.25f;
            probe={};
            queue={};
            probe.update(ctl,now,true,queue,maximum);
            const auto floor=mode==2 && minimum<q?minimum:q;
            run(7500,17000,false,true);
            assert(ctl.topSteps()==floor && ctl.bottomSteps()==3);
            run(7500,3000,false,true);
            assert(!ctl.level && ctl.topSteps()==q);
            run(7500,-2,false,true);
            assert(ctl.topSteps()==floor && ctl.bottomSteps()==3);
        }
    }
    std::printf("PASS Vulkan mode %d, 1x to 2x ceilings, GPU time, queue fallback, target gates, recovery, unsupported settings\n", mode);
}
