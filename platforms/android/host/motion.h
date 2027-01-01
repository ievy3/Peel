// SPDX-License-Identifier: GPL-3.0-or-later
// The phone's motion between Java's sensor events and the core, in the core's axes, g and rad/s (Motion.java).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

class PhoneMotion {
    std::mutex lock;
    float now[6] = {}, used[6] = {}; // used: what the core reads at the moment, never parts of two events
    bool known = false, given = false;
    double turned = -1, read = -1;
public:
    static constexpr double STALE = 0.1, PAUSE = 1;
    void put(bool turn, float x, float y, float z, double t) {
        if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
        const float most = turn ? 30 : 16; // the 3DS has 16 bits for each
        std::lock_guard l(lock);
        float *to = now + (turn ? 3 : 0);
        to[0] = std::clamp(x, -most, most); to[1] = std::clamp(y, -most, most); to[2] = std::clamp(z, -most, most);
        if (turn) turned = t; else known = true;
    }
    void off() {
        std::lock_guard l(lock);
        known = false;
        turned = -1;
    }
    /** first: the game has begun to ask, for the first time or after a pause. */
    bool get(unsigned id, float *value, double t, bool *first) {
        std::lock_guard l(lock);
        *first = read < 0 || t - read > PAUSE;
        read = t;
        if (id % 3 == 0) {
            memcpy(used, now, sizeof used);
            given = known;
            // An old turn would go on for ever. The last gravity is still the best guess.
            if (turned < 0 || t - turned > STALE) used[3] = used[4] = used[5] = 0;
        }
        if (!given || !known) return false;
        *value = used[id];
        return true;
    }
    double idle(double t) {
        std::lock_guard l(lock);
        return read < 0 ? 1e9 : t - read;
    }
};
