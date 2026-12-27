// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <linux/input.h>
#include <sys/ioctl.h>
#include "play-card/stick-calibration.h"

struct StickWizard {
    bool active=false, connected=false, measuring=false, reset=false, failed=false, saved=false;
    stick_axis axes[2]{};
    int raw[2]{};

    void start() { *this=StickWizard{};active=true; }
    void sample(const input_absinfo pair[2]) {
        for (int i=0;i<2;i++) {
            auto &s=axes[i];
            if (s.min!=pair[i].minimum || s.max!=pair[i].maximum) measuring=connected=false;
            s.min=pair[i].minimum;s.max=pair[i].maximum;
            if(!stick_range_ok(s)) {connected=measuring=false;return;}
            raw[i]=std::clamp(pair[i].value,s.min,s.max);
        }
        if(!connected) saved=stick_load(PEEL_STICK_PATH,axes);
        connected=true;
        if(measuring && !reset) for(int i=0;i<2;i++) {
            axes[i].low=std::min(axes[i].low,raw[i]);
            axes[i].high=std::max(axes[i].high,raw[i]);
        }
    }
    // Reuse the library's evdev handles. Do not consume or grab input events here.
    void pollPad(const int *fds,int n,int* right=nullptr) {
        if(right)right[0]=right[1]=0;
        for(int i=0;i<n;i++) {
            char name[80]={};
            input_absinfo pair[2]{};
            if(ioctl(fds[i],EVIOCGNAME(sizeof name-1),name)>0 && !strcmp(name,PEEL_STICK_PAD) &&
               !ioctl(fds[i],EVIOCGABS(ABS_X),pair) && !ioctl(fds[i],EVIOCGABS(ABS_Y),pair+1)) {
                sample(pair);
                static const int board=stick_board();
                if(right && board!=STICK_SINGLE)for(int a=0;a<2;a++) {
                    input_absinfo axis{};
                    if(ioctl(fds[i],EVIOCGABS(a?ABS_RY:ABS_RX),&axis))continue;
                    stick_axis range{axis.minimum,axis.maximum,0,0,0};
                    if(stick_range_ok(range))right[a]=stick_scale(range,axis.value,0);
                }
                return;
            }
        }
        connected=measuring=false;
    }
    bool centered() const {
        if(!connected) return false;
        for(int i=0;i<2;i++) {
            auto s=axes[i];
            if(measuring) {
                if(abs(raw[i]-s.center)>(s.max-s.min)/20) return false;
            } else {
                s.center=raw[i];
                if(!stick_center_ok(s)) return false;
            }
        }
        return true;
    }
    bool complete() const {return measuring && stick_axis_ok(axes[0]) && stick_axis_ok(axes[1]);}
    int reach(int dir) const {
        if(!measuring) return 0;
        const auto &s=axes[dir/2];
        return dir%2 ? (s.high-s.center)*100/(s.max-s.center) :
                       (s.center-s.low)*100/(s.center-s.min);
    }
    void press(Key k,string& notice) {
        if(k==Key::B || k==Key::MENU) {
            if(reset) reset=false; else active=false;
            failed=false;return;
        }
        if(k==Key::X) {reset=!reset;failed=false;return;}
        if(k!=Key::A) return;
        if(reset) {
            failed=unlink(PEEL_STICK_PATH)!=0 && errno!=ENOENT;
            if(!failed) {notice="reset";active=false;}
            return;
        }
        if(!centered()) return;
        if(!measuring) {
            for(int i=0;i<2;i++) axes[i].low=axes[i].high=axes[i].center=raw[i];
            measuring=true;return;
        }
        if(!complete()) return;
        peel::Values values;
        for(int i=0;i<2;i++) {
            auto s=axes[i];
            char line[96];
            snprintf(line,sizeof line,"%d %d %d %d %d",s.min,s.max,s.center,s.low,s.high);
            values[i?"y":"x"]=line;
        }
        failed=!peel::save(PEEL_STICK_PATH,values);
        if(!failed) {notice="calibrated";active=false;}
    }
};
