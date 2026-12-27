// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstring>
#include "video_core/peel_dynamic.h"
#include "scale-readout.h"

int main() {
    unsetenv("PEEL_BOTTOM_SCALE");
    unsetenv("PEEL_TOP_MIN");
    unsetenv("PEEL_BOTTOM_MIN");
    PeelGL::ScaleControl ctl;
    for(int mode : {1,2}) {
        ctl.begin(mode,0,true,3.f);
        assert(!ctl.failed && ctl.mode==mode);
        auto check=[&] {
            assert(scale_quarters(ctl.status(),0)==ctl.topSteps());
            assert(scale_quarters(ctl.status(),1)==ctl.bottomSteps());
        };
        assert(!strcmp(scale_label(ctl.status(),0),"3x"));
        for(unsigned i=0;i<18;i++) {
            check();
            ctl.bottom(1);
            ctl.independent=ctl.upperSamples=ctl.upperBusy=16;
            if(!ctl.step(true,1))break;
        }
        assert(ctl.bottomSteps()==3 && ctl.topSteps()==(mode==1?12:4));
        while(ctl.level) {
            assert(ctl.step(false,2));
            check();
        }
        assert(ctl.bottomSteps()==12 && ctl.topSteps()==12);
        ctl.begin(mode,0,true,3.25f);
        assert(ctl.failed && !ctl.mode);
    }
    puts("PASS Duo Lite 3x ceiling, dual-panel quarter steps, limits and recovery");
}
