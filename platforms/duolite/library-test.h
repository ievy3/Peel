// SPDX-License-Identifier: GPL-3.0-or-later
#include "src/scanout.h"
#include "src/touch_geometry.h"
static int duo_test() {
    auto require=[](bool ok, const char* what) {
        if(!ok) throw std::runtime_error(what);
    };
    const auto words=language("ko");
    const vector<Item> items{inputTest(words)};
    Catalog model(items);
    model.welcome=false;
    model.updates.open=false;
    View v(1280,960,peel::KO);
    v.render(words,model);
    const int width=1080,height=1920,pitch=1088;
    vector<uint32_t> rotated(pitch*height,0xfefefefe);
    banana::fitScanout((uint8_t*)rotated.data(),pitch*4,width,height,270,
                       v.panels[0].data(),v.w,v.h);
    require(rotated[0]==0 && rotated[width]==0xfefefefe &&
            rotated[height*pitch-1]==0xfefefefe,"Upper panel pitch");
    require(rotated[960*pitch+540]==v.panels[0][480*1280+639],"Upper panel rotation");
    auto saved=v.panels[1];
    model.key(Key::X);
    require(model.editing,"Open settings");
    v.settings(words,items[0],model.prefs,model.empty(),&model);
    require(saved!=v.panels[1],"Settings pixels unchanged");
    require(!strcmp(PEEL_STICK_PAD,"Retroid Pocket Duo Lite Gamepad"),"Pad profile");
    require(stick_board()==STICK_DUOLITE && peel::dualStick(v.w),"Right stick hidden on 1280-wide panel");
    peel::Values cfg;
    cfg[peel::mapKey(1)]=peel::mapCodes[MAP_RIGHT];
    require(peel::mapChoice(cfg,1,MAP_DPAD)==MAP_RIGHT,"Right stick mapping lost");
    auto p=banana::touchPoint(1,1,0,v.w,v.h);
    require(p.x==1279 && p.y==959,"Bottom touch bounds");
    require(!model.updates.startup,"Release updater enabled");
    puts("PASS Duo Lite ARM picker, homebrew list, Korean settings, padded scanout and both sticks");
    return 0;
}
