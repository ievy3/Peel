// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// New cores publish quarter steps. Older cores only set the reduction flags.
static inline unsigned scale_quarters(unsigned status,int bottom) {
    unsigned steps=(status>>(bottom?12:8))&15u;
    if (steps>=3 && steps<=8) return steps;
    return status&(bottom?4u:8u)?3u:4u;
}
static inline const char* scale_label(unsigned status,int bottom) {
    static const char* const labels[]={"0.75x","1x","1.25x","1.5x","1.75x","2x"};
    return labels[scale_quarters(status,bottom)-3];
}
