// SPDX-License-Identifier: GPL-3.0-or-later
// Used by the active renderer. Only the published summary crosses threads.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace PeelGL {
// Match the fixed bottom choices. Zero means inherit the internal resolution.
inline float ConfiguredBottomScale() {
    const char* env=std::getenv("PEEL_BOTTOM_SCALE");
    const std::string_view s=env?env:"";
    if (s=="0.75") return 0.75f;
    if (s=="1") return 1.f;
    if (s=="1.25") return 1.25f;
    if (s=="1.5") return 1.5f;
    if (s=="2") return 2.f;
    return 0.f;
}

// Only Both can lower the top screen. Profiles without an explicit
// preference retain native resolution, including older dual profiles.
inline unsigned ConfiguredTopFloor() {
    const char* env=std::getenv("PEEL_TOP_MIN");
    const std::string_view s=env?env:"";
    if (s=="0.75") return 3;
    if (s=="1.25") return 5;
    if (s=="1.5") return 6;
    return 4;
}

struct ScaleControl {
    int mode{}; // 0 fixed, 1 lower only, 2 both
    // Count only adaptive drops. A user ceiling is not a reduction to undo.
    unsigned ceiling{4}, topFloor{4}, bottomCeiling{4}, level{}, topDrop{}, changes{};
    bool lowerReduced{}, upperReduced{};
    unsigned bottomDrop() const { return level-topDrop; }
    unsigned topSteps() const { return ceiling-topDrop; }
    unsigned bottomSteps() const { return bottomCeiling-bottomDrop(); }
    float topScale() const { return topSteps()*0.25f; }
    float bottomScale() const { return bottomSteps()*0.25f; }
    uint64_t holdUntil{}, last{}, bottomSeen{};
    bool blocked{}, failed{}, observed{}, upperWork{}, lowerWork{}, transition{};
    unsigned samples{}, busy{}, clear{}, settled{}, independent{}, upperSamples{}, upperBusy{};
    bool freshBottom{}, recoveryWindow{};

    void clearVotes() {
        samples=busy=clear=settled=independent=upperSamples=upperBusy=0;
        upperWork=freshBottom=recoveryWindow=false;
    }
    void begin(int request,uint64_t now,bool supported,float maximum=1.f) {
        *this={};
        if (request==1 || request==2) {
            if (!supported || !(maximum>=1.f && maximum<=2.f)) { failed=true; return; }
            ceiling=static_cast<unsigned>(maximum*4);
            if (ceiling*0.25f!=maximum) { failed=true; return; }
            const unsigned floor=ConfiguredTopFloor();
            topFloor=floor<ceiling ? floor : ceiling;
            const unsigned limit=static_cast<unsigned>(ConfiguredBottomScale()*4);
            bottomCeiling=limit && limit<ceiling ? limit : ceiling;
            mode=request;
            holdUntil=now+4000000;
        }
    }
    unsigned status() const {
        // Keep legacy flags and change counter. Bits 8..15 carry live quarter steps.
        const unsigned live=mode ? (topSteps()<<8) | (bottomSteps()<<12) : 0;
        return live | (mode?1u:0u) | (observed?2u:0u) | (bottomDrop()?4u:0u) | (topDrop?8u:0u) |
               (failed?16u:0u) | (lowerReduced?64u:0u) | (upperReduced?128u:0u) |
               ((changes>65535?65535:changes)<<16);
    }
    void bottom(uint64_t now) { observed=freshBottom=true; bottomSeen=now; }
    bool recentBottom(uint64_t now) const {
        return observed && now>=bottomSeen && now-bottomSeen<250000;
    }
    bool step(bool down,uint64_t now) {
        if (down) {
            const bool lower=bottomSteps()>3 && independent>=12 && recentBottom(now);
            // Prefer the bottom on ties. Without a reducible lower target,
            // require upper 3D draws in at least 16 GPU-bound samples.
            const bool upper=mode==2 && topSteps()>topFloor &&
                (lower ? topSteps()>bottomSteps() && upperSamples>=12 : upperBusy>=16);
            if (upper) {
                ++topDrop;
                upperReduced=true;
            } else if (lower) {
                lowerReduced=true;
            } else {
                clearVotes();
                return false;
            }
            ++level;
        } else {
            // Restore the smaller screen first, preferring upper on ties.
            // An upper-only drop must never be charged to the bottom.
            if (topDrop && (!bottomDrop() || topSteps()<=bottomSteps())) --topDrop;
            --level;
        }
        clearVotes();
        ++changes;
        holdUntil=now+8000000;
        return true;
    }
    // OpenGL can skip submitting a fence if no eligible target needs a vote.
    bool needsProbe(uint64_t now) {
        if (blocked) {
            blocked=false;
            if (holdUntil<now+1500000) holdUntil=now+1500000;
        }
        if (mode && !failed && now>=holdUntil &&
            (level || (bottomSteps()>3 && recentBottom(now)) || (mode==2 && topSteps()>topFloor && upperWork)))
            return true;
        clearVotes();
        last=0; // a deliberate pause is not a late frame
        return false;
    }
    // A late CPU frame by itself never votes to reduce resolution. Only a submitted
    // GPU fence still outstanding beyond one display budget counts as pressure.
    bool sample(uint64_t now,uint64_t age,bool pending) {
        return vote(now, pending && age>=16000, !pending && age<=19000, age>60000,
                    !pending && age<=37000);
    }
    bool vote(uint64_t now,bool pressure,bool headroom,bool stale,bool completed=false) {
        if (!mode) return false;
        bool gap=last && (now<=last || now-last>500000);
        last=now;
        if (gap || blocked || stale) {
            blocked=false;
            clearVotes();
            if (holdUntil<now+1500000) holdUntil=now+1500000;
            return false;
        }
        if (now<holdUntil) { clearVotes(); return false; }
        if (freshBottom && recentBottom(now)) ++independent;
        freshBottom=false;
        if (upperWork) {
            ++upperSamples;
            if (pressure) ++upperBusy;
        }
        upperWork=false;
        if (pressure) ++busy;
        else if (headroom) ++clear;
        if (completed) ++settled;
        if (++samples<24) return false;
        if (busy>=16) return step(true,now);
        // Recover one step after two clean 30 Hz fence windows.
        const bool stable=level && settled==24 && !busy;
        if (level && !busy && (clear>=22 || (stable && recoveryWindow)))
            return step(false,now);
        clearVotes();
        recoveryWindow=stable;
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
