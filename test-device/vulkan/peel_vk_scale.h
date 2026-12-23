// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>
#include <optional>
#include "video_core/peel_dynamic.h"

namespace PeelVK {

// Only the decoder/render thread writes this state. The frontend reads scaleReport.
class ScaleProbe {
    bool started{};
    uint64_t first{}, previous{}, gpu_us{}, frames{}, sent{}, tick{}, next{};
    std::optional<std::chrono::nanoseconds> measured;

public:
    // Reuse the existing query results. Reading the scheduler twice would consume
    // samples belonging to the emulator's own timing and performance statistics.
    void record(std::optional<std::chrono::nanoseconds> busy) {
        measured = busy;
    }

    template<class Semaphore>
    void update(PeelGL::ScaleControl& ctl, uint64_t now, bool supported, Semaphore& queue, float maximum = 1.f) {
        if (!started) {
            ctl.begin(PeelGL::RequestedScaleMode(), now, supported, maximum);
            started = true;
            first = now;
        }
        if (!ctl.mode) return;
        if (!supported) {
            ctl.failed = ctl.transition = true;
            ctl.mode = ctl.level = ctl.topDrop = 0;
            return;
        }
        if (ctl.lowerWork) {
            ctl.bottom(now);
            ctl.lowerWork = false;
        }
        const bool gap = previous && (now <= previous || now - previous > 60000);
        previous = now;
        if (gap || ctl.blocked) {
            first = now;
            frames = gpu_us = tick = 0;
            measured.reset();
            ctl.vote(now, false, false, true);
            return;
        }
        if (measured) {
            // Completed submissions can arrive in bursts. Average over several
            // VBlanks and require actual GPU work for most of the elapsed time.
            tick = 0;
            gpu_us += std::chrono::duration_cast<std::chrono::microseconds>(*measured).count();
            measured.reset();
            ++frames;
            const uint64_t elapsed = now - first;
            if (elapsed < 80000 || frames < 3) return;
            const bool pressure = gpu_us >= 16000 * frames && gpu_us * 5 >= elapsed * 4;
            const bool headroom = gpu_us > 0 && gpu_us <= 12000 * frames &&
                                  gpu_us * 4 <= elapsed * 3;
            ctl.transition = ctl.vote(now, pressure, headroom, elapsed > 250000);
            first = now;
            frames = gpu_us = 0;
        } else {
            // Some queue families have no timestamp queries. Observe one already
            // submitted tick without waiting or submitting extra GPU work.
            first = now;
            frames = gpu_us = 0;
            if (tick && now - sent >= 16000) {
                queue.Refresh();
                ctl.transition = ctl.sample(now, now - sent, !queue.IsFree(tick));
                tick = 0;
            }
            if (!tick && !ctl.transition && now >= next && queue.CurrentTick() > 1) {
                tick = queue.CurrentTick() - 1;
                sent = now;
                next = now + 80000;
            }
        }
    }
};

} // namespace PeelVK
