// SPDX-License-Identifier: GPL-3.0-or-later
// What the core reads of the phone's motion: nothing, whole samples, old ones.
#include "motion.h"
#undef NDEBUG
#include <cassert>
#include <cstdio>

int main() {
    PhoneMotion m;
    float v = 9;
    bool first;
    assert(!m.get(0, &v, 10, &first) && first && v == 9);
    assert(!m.get(1, &v, 10.01, &first) && !first);
    m.put(true, 1, 2, 3, 10.02); // a turn alone says nothing about where down is
    assert(!m.get(0, &v, 10.02, &first));
    m.put(false, .1f, -.9f, .2f, 10.03);
    const float want[] = {.1f, -.9f, .2f, 1, 2, 3};
    for (unsigned i = 0; i < 6; i++) assert(m.get(i, &v, 10.04, &first) && v == want[i] && !first);
    // An event in the middle of three values waits for the next three.
    m.get(0, &v, 10.05, &first);
    m.put(false, 5, 6, 7, 10.05);
    assert(m.get(1, &v, 10.05, &first) && v == -.9f && m.get(2, &v, 10.05, &first) && v == .2f);
    assert(m.get(0, &v, 10.06, &first) && v == 5);
    // No more events: the turn ends, the gravity stays.
    assert(m.get(3, &v, 10.1, &first) && v == 1);
    for (unsigned i = 3; i < 6; i++) assert(m.get(i, &v, 10.13, &first) && v == 0);
    assert(m.get(0, &v, 10.13, &first) && v == 5);
    assert(m.get(0, &v, 60, &first) && v == 5 && first); // after a pause
    assert(m.idle(62) == 2);
    m.put(false, 99, -99, NAN, 62);
    assert(m.get(0, &v, 62, &first) && v == 5);
    m.put(true, 99, -99, 0, 62);
    assert(m.get(3, &v, 62, &first) && v == 30 && m.get(4, &v, 62, &first) && v == -30);
    m.off();
    assert(!m.get(1, &v, 62, &first) && !m.get(0, &v, 62, &first) && !m.get(3, &v, 62, &first));
    puts("PASS phone motion: whole samples, an old turn ends, gravity stays, off");
}
