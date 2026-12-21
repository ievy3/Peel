// SPDX-License-Identifier: GPL-3.0-or-later
// Used by the active renderer. Only the published summary crosses threads.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace PeelGL {
struct ScaleControl {
    int mode{}; // 0 fixed, 1 lower only, 2 lower first, then upper 3D
    // Quarter-scale steps. level counts reductions across both screens.
    unsigned ceiling{4}, level{}, topDrop{}, changes{}, busy{}, clear{}, independent{};
    bool lowerReduced{}, upperReduced{};
    unsigned bottomDrop() const { return level-topDrop; }
    float topScale() const { return (ceiling-topDrop)*0.25f; }
    float bottomScale() const { return (ceiling-bottomDrop())*0.25f; }
    uint64_t holdUntil{}, last{}, bottomSeen{};
    bool blocked{}, failed{}, observed{}, upperWork{}, lowerWork{}, transition{};
    unsigned upperSamples{}, samples{};

    void clearVotes() {
        samples=busy=clear=independent=upperSamples=0;
        upperWork=false;
    }
    void begin(int request,uint64_t now,bool supported,float maximum=1.f) {
        *this={};
        if (request==1 || request==2) {
            if (!supported || !(maximum>=1.f && maximum<=2.f)) { failed=true; return; }
            ceiling=static_cast<unsigned>(maximum*4);
            if (ceiling*0.25f!=maximum) { failed=true; return; }
            mode=request;
            holdUntil=now+4000000;
        }
    }
    unsigned status() const {
        // Keep legacy flags and change counter. Bits 8..15 carry live quarter steps.
        const unsigned live=mode ? ((ceiling-topDrop)<<8) | ((ceiling-bottomDrop())<<12) : 0;
        return live | (mode?1u:0u) | (observed?2u:0u) | (bottomDrop()?4u:0u) | (topDrop?8u:0u) |
               (failed?16u:0u) | (lowerReduced?64u:0u) | (upperReduced?128u:0u) |
               ((changes>65535?65535:changes)<<16);
    }
    void bottom(uint64_t now) { observed=true; bottomSeen=now; }
    bool step(bool down,uint64_t now) {
        // Prefer the lower screen on ties. Only reduce a proven upper 3D target.
        const bool upper=mode==2 && topDrop<bottomDrop() && upperSamples>=12;
        clearVotes();
        if (down) {
            if (upper) ++topDrop;
            else if (bottomDrop()>=ceiling-3) return false;
            ++level;
            lowerReduced=true;
            upperReduced |= upper;
        } else {
            // Restore the upper screen first when both are at the same scale.
            if (topDrop==bottomDrop()) --topDrop;
            --level;
        }
        ++changes;
        holdUntil=now+8000000;
        return true;
    }
    // A late CPU frame by itself never votes to reduce resolution. Only a submitted
    // GPU fence still outstanding beyond one display budget counts as pressure.
    bool sample(uint64_t now,uint64_t age,bool pending) {
        return vote(now, pending && age>=16000, !pending && age<=19000, age>60000);
    }
    // Both renderers require the same screen evidence, warmup and cooldown.
    bool vote(uint64_t now,bool pressure,bool headroom,bool stale) {
        if (!mode) return false;
        bool gap=last && (now<=last || now-last>500000);
        last=now;
        if (gap || blocked || stale) {
            blocked=false;
            clearVotes();
            if (holdUntil<now+1500000) holdUntil=now+1500000;
            return false;
        }
        if (now<holdUntil) { upperWork=false; return false; }
        if (bottomSeen && now>=bottomSeen && now-bottomSeen<250000) ++independent;
        if (upperWork) ++upperSamples;
        upperWork=false;
        if (pressure) ++busy;
        else if (headroom) ++clear;
        if (++samples<24) return false;
        samples=0;
        // Require sustained pressure, repeated lower-only draws and fresh evidence.
        if (busy>=16 && independent>=12 && now-bottomSeen<250000)
            return step(true,now);
        if (clear>=22 && !busy && level) return step(false,now);
        clearVotes();
        return false;
    }
};
inline ScaleControl dynamicScale;
inline std::atomic<unsigned> scaleReport{};
inline int RequestedScaleMode() {
    static const int mode=[] {
        const char* s=std::getenv("PEEL_DYNAMIC_SCALE");
        return s && (*s=='1' || *s=='2') && !s[1] ? *s-'0' : 0;
    }();
    return mode;
}
} // namespace PeelGL
