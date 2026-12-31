// SPDX-License-Identifier: GPL-3.0-or-later
#include "src/scanout.h"
#include "src/touch_geometry.h"
static int duo_test(bool panels=false) {
    auto require=[](bool ok, const char* what) {
        if(!ok) throw std::runtime_error(what);
    };
    const auto words=language("ko");
    const vector<Item> items{inputTest(words)};
    Catalog model(items);
    model.welcome=false;
    model.updates.open=false;
    View v(1280,960,peel::KO,1707);
    model.columns=v.gridColumns();
    require(model.columns==6 && model.page()==12,"Wide library grid");
    // Optional on-device smoke test. Only use it from a launcher that has
    // already released both panels. No evdev events or profile changes.
    banana::Display display;
    auto show=[&] {
        if(!panels)return;
        const uint32_t* screens[]={v.panels[0].data(),v.panels[1].data()};
        banana::Damage damage[]={{0,0,v.topW,v.h},{0,0,v.w,v.h}};
        require(display.present(screens,damage),"Duo Lite panel commit");
        for(int tries=0;display.flipPending() && tries<10;++tries) {
            pollfd fd={display.pollFd(),POLLIN,0};
            if(poll(&fd,1,200)>0 && (fd.revents&POLLIN)) display.handleEvents();
        }
        require(!display.flipPending(),"Duo Lite panel flip timeout");
        usleep(1500000);
    };
    if(panels) {
        string error;
        if(!display.open(env("BANANA_TOP","DSI-1"),error))throw std::runtime_error(error);
        require(display.width(0)==v.topW && display.width()==v.w && display.height()==v.h,"Duo Lite panel dimensions");
    }
    v.render(words,model);
    show();
    const int width=1080,height=1920,pitch=1088;
    vector<uint32_t> rotated(pitch*height,0xfefefefe);
    banana::fitScanout((uint8_t*)rotated.data(),pitch*4,width,height,270,
                       v.panels[0].data(),v.topW,v.h);
    require(rotated[0]==v.ui(ink) && rotated[width-1]==v.ui(ink) && rotated[width]==0xfefefefe &&
            rotated[height*pitch-1]==0xfefefefe,"Upper panel pitch");
    require(rotated[960*pitch+540]==v.panels[0][480*v.topW+852],"Upper panel rotation");
    // The rule under the heading reaches the same margin on both sides.
    const auto* rule=v.panels[0].data()+v.px(116)*v.topW;
    require(rule[v.origin(0)+v.px(320)]!=v.ui(ink) && rule[v.topW-60]!=v.ui(ink) && rule[v.topW-20]==v.ui(ink) &&
            rule[60]!=v.ui(ink) && rule[20]==v.ui(ink),"Upper panel margins");
    auto saved=v.panels[1];
    model.key(Key::X);
    require(model.editing,"Open settings");
    v.settings(words,items[0],model.prefs,model.empty(),&model);
    show();
    require(saved!=v.panels[1],"Settings pixels unchanged");
    require(!strcmp(PEEL_STICK_PAD,"Retroid Pocket Duo Lite Gamepad"),"Pad profile");
    require(stick_board()==STICK_DUAL && peel::dualStick(v.w),"Right stick hidden on 1280-wide panel");
    peel::Values cfg;
    cfg[peel::mapKey(1)]=peel::mapCodes[MAP_RIGHT];
    require(peel::mapChoice(cfg,1,MAP_DPAD)==MAP_RIGHT,"Right stick mapping lost");
    auto p=banana::touchPoint(1,1,0,v.w,v.h);
    require(p.x==1279 && p.y==959,"Bottom touch bounds");
    require(peel::options[0].choices.back().value=="3","Duo Lite 3x option missing");
    require(!model.updates.startup,"Release updater enabled");
    require(string(PEEL_DATA_ROOT)=="/data/peel-duolite","Duo Lite data path");
    require(string(PEEL_APP_ROOT)=="/data/store/apps/peel-duolite","Duo Lite launcher path");
    require(!model.prefs.gameCpuGeometry && !model.prefs.gameHalf && !model.prefs.gameLookahead,
            "Unexpected per-title renderer default");
    require(model.prefs.preset.empty() && !model.prefs.hasPreset(DISPLAY_VK_DRIVER),"Unexpected per-title preset");
    puts("PASS Duo Lite ARM picker, homebrew list, Korean settings, padded scanout and both sticks");
    return 0;
}

static int platform_library_test(int argc, char** argv) {
    if (argc==2 && string(argv[1])=="--duo-test") return duo_test();
    if (argc==2 && string(argv[1])=="--duo-panel-test") return duo_test(true);
    return -1;
}
