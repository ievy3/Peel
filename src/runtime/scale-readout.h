// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../include/peel_paths.h"

// Above 3.75x a quarter step count needs one bit more, and the change counter behind it one step less room.
enum { SCALE_BITS=PEEL_MAX_SCALE>3?5:4 };
static inline unsigned scale_changes(unsigned status) { return status>>(8+2*SCALE_BITS); }
// New cores publish quarter steps. Older cores only set the reduction flags.
static inline unsigned scale_quarters(unsigned status,int bottom) {
    unsigned steps=(status>>(bottom?8+SCALE_BITS:8))&((1u<<SCALE_BITS)-1);
    if (steps>=3 && steps<=4*PEEL_MAX_SCALE) return steps;
    return status&(bottom?4u:8u)?3u:4u;
}
static inline const char* scale_label(unsigned status,int bottom) {
    static const char* const labels[]={"0.75x","1x","1.25x","1.5x","1.75x","2x"
#if PEEL_MAX_SCALE >= 3
        ,"2.25x","2.5x","2.75x","3x"
#endif
#if PEEL_MAX_SCALE >= 6
        ,"3.25x","3.5x","3.75x","4x","4.25x","4.5x","4.75x","5x","5.25x","5.5x","5.75x","6x"
#endif
    };
    return labels[scale_quarters(status,bottom)-3];
}
