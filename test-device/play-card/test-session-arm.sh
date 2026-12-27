#!/usr/bin/env bash
# Exercise the shipped ARM64 parsers and the libretro callback without opening a game.
set -euo pipefail
td=$(cd "$(dirname "$0")/.." && pwd)
. "$td/sources.sh"
src=$(realpath "${1:?extracted v0.1.4 source tree}")
runtime=$(realpath "${2:?extracted runtime directory}")
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
stage_app "$tmp/standalone"
ln -s "$td/../platforms" platforms
mkdir runtime
cp "$runtime/pinyin.bin" runtime/
mv standalone/front front
python3 -IB - "$tmp/standalone" <<'PY'
import sys, contextlib, io, hashlib
from pathlib import Path
sys.path.insert(0,sys.argv[1])
import manage as m
m.ROOT=Path.cwd()
m.LEGACY=m.ROOT/"legacy"
id="0004000000123400"
p=m.cheat_file(id)
p.parent.mkdir(parents=True)
p.write_text("[First]\n00000000 00000000\n[Second]\n00000000 00000000\n")
with contextlib.redirect_stdout(io.StringIO()):
    m.cheat_action("cheat-toggle",id,1,hashlib.sha256(p.read_bytes()).hexdigest())
Path("codes.txt").write_bytes(p.read_bytes())
PY
cat > session.c <<'C'
#define main unused_main
#include "front/peel.c"
#undef main
#include <assert.h>
void check_sticks(void (*bind_state)(retro_input_state_t),retro_input_state_t read_state) {
    bind_state(input_state);
    for(int k=0;k<2;k++)for(int a=0;a<2;a++)
        st_rng[k][a]=(struct stick_axis){-1800,1800,0,-1600,1600};
    st_calibrated[0]=1;
    for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++) {
        sample_axis(0,0,x*1600);sample_axis(0,1,y*1600);
        sample_axis(1,0,-x*900);sample_axis(1,1,x*900);
        publish_sticks(2);
        mapped=map_sticks(&map_controls,0,stick[0],stick[1],0,0,0);
        int magnitude=x && y?23169:32767;
        assert(read_state(0,RETRO_DEVICE_ANALOG,0,0)==x*magnitude);
        assert(read_state(0,RETRO_DEVICE_ANALOG,0,1)==y*magnitude);
        assert(!read_state(0,RETRO_DEVICE_ANALOG,1,0));
        assert(!read_state(0,RETRO_DEVICE_ANALOG,1,1));
    }
    map_controls.deadzone_pct=15;
    onboard_pad=0;
    for(int sign=-1;sign<=1;sign+=2) {
        sample_axis(0,0,sign*1250);sample_axis(0,1,0);
        sample_axis(1,0,-sign*1600);sample_axis(1,1,sign*1600);
        publish_sticks(2);
        mapped=map_sticks(&map_controls,0,stick[0],stick[1],0,0,0);
        assert(builtin_priority_used && read_state(0,RETRO_DEVICE_ANALOG,0,0)==sign*26390);
        assert(!read_state(0,RETRO_DEVICE_ANALOG,0,1));
        mapped=map_sticks(&map_controls,0,sign*32000,sign*3200,0,-sign*2200,-sign*5500);
        assert(read_state(0,RETRO_DEVICE_ANALOG,0,0)==sign*32000);
        assert(!read_state(0,RETRO_DEVICE_ANALOG,0,1));
        assert(!read_state(0,RETRO_DEVICE_ANALOG,1,0));
        assert(read_state(0,RETRO_DEVICE_ANALOG,1,1)==-sign*5500);
    }
    map_controls.deadzone_pct=0;
    mapped=map_sticks(&map_controls,0,1,-2,0,3,-4);
    assert(read_state(0,RETRO_DEVICE_ANALOG,0,1)==-2 && read_state(0,RETRO_DEVICE_ANALOG,1,0)==3);
    puts("PASS ARM64 core callback, 8 directions, neutral, cross-axis drift and 0% bypass");
}
void check_motion(bool (*sensors)(struct retro_sensor_interface*)) {
    struct retro_sensor_interface api={0};
    tilt_init(false,15);
    assert(sensors(&api));
    assert(api.set_sensor_state(0,RETRO_SENSOR_ACCELEROMETER_ENABLE,60));
    assert(api.set_sensor_state(0,RETRO_SENSOR_GYROSCOPE_ENABLE,60));
    assert(!tilt.enabled);
    tilt_enable(true,false);
    tilt_poll(true,false,32767,0,1);
    assert(api.get_sensor_input(0,RETRO_SENSOR_GYROSCOPE_Z)>0);
    for(int i=1;i<20;++i)tilt_poll(true,false,32767,0,1+i/60.);
    assert(api.get_sensor_input(0,RETRO_SENSOR_ACCELEROMETER_X)<-.99f);
    assert(api.get_sensor_input(0,RETRO_SENSOR_GYROSCOPE_Z)==0);
    for(int i=20;i<40;++i)tilt_poll(false,false,0,0,1+i/60.);
    assert(api.get_sensor_input(0,RETRO_SENSOR_ACCELEROMETER_Y)==-1);
    puts("PASS ARM64 sensor interface, gravity, angular rate and return to level");
}
void run_session(void (*init)(retro_environment_t), bool (*active)(void)) {
    logf_=stderr;
    init(env_cb);
    for(int i=0;i<1000;++i) {
        ff_active=i&1;
        assert(active()==(bool)ff_active);
    }
    ff_active=1;
    // Hold the real core callback active longer than the reported 15–20 s freeze.
    // Only the timing loop runs here, not a guest game.
    struct ff_clock speed={0};
    double begin=now();
    int frames=0;
    while (now()-begin < 22) {
        double t=now();
        assert(active());
        ff_wait(ff_deadline(&speed,1,60,t,now()));
        ++frames;
    }
    double elapsed=now()-begin;
    assert(frames>0 && frames<=elapsed*120+1);
    printf("2x pacing: %d calls, %.2f s, %.1f/s\n",frames,elapsed,frames/elapsed);
    ff_active=0;
    assert(!active());
}
C
cat > test.cpp <<'CPP'
#include <cassert>
#include <cstdio>
#include <dlfcn.h>
#include <libretro.h>
#include "peel_api.h"
#include "core/cheats/gateway_cheat.h"
extern "C" void check_motion(bool (*)(retro_sensor_interface*));
extern "C" void check_sticks(void (*)(retro_input_state_t),retro_input_state_t);
extern "C" void run_session(void (*)(retro_environment_t), bool (*)());
int main(int argc,char** argv) {
    assert(argc==2);
    void* core=dlopen(argv[1],RTLD_NOW);
    if (!core) { puts(dlerror()); return 1; }
    auto install=reinterpret_cast<void(*)(retro_environment_t)>(dlsym(core,"retro_set_environment"));
    auto ff=reinterpret_cast<bool(*)()>(dlsym(core,"_ZN8LibRetro16IsFastForwardingEv"));
    assert(install && ff);
    auto bind_state=reinterpret_cast<decltype(&retro_set_input_state)>(dlsym(core,"retro_set_input_state"));
    auto read_state=reinterpret_cast<retro_input_state_t>(dlsym(core,"_ZN8LibRetro10CheckInputEjjjj"));
    assert(bind_state && read_state);
    check_sticks(bind_state,read_state);
    auto render=reinterpret_cast<decltype(&peel_render_metrics_v1)>(dlsym(core,"peel_render_metrics_v1"));
    assert(render);
    peel_render_metrics metrics{};
    metrics.size=4;
    assert(render(&metrics)==PEEL_BAD_ARGUMENT);
    metrics.size=32;
    metrics.presents=0x12345678;
    assert(render(&metrics)==0 && metrics.version==1 && metrics.size==32 && metrics.presents==0x12345678);
    metrics.size=sizeof metrics;
    assert(render(&metrics)==0 && metrics.size==sizeof metrics && metrics.version==1);
    puts("PASS r26 Play Card render metrics, 32-byte prefix and full counters");
    run_session(install,ff);
    auto sensors=reinterpret_cast<bool(*)(retro_sensor_interface*)>(
        dlsym(core,"_ZN8LibRetro18GetSensorInterfaceEP22retro_sensor_interface"));
    assert(sensors);
    check_motion(sensors);
    // r24u's exported C++ ABI. Never run the dummy codes.
    auto read=reinterpret_cast<decltype(&Cheats::GatewayCheat::LoadFile)>(
        dlsym(core,"_ZN6Cheats12GatewayCheat8LoadFileERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE"));
    assert(read);
    auto cheats=read("codes.txt");
    assert(cheats.size()==2 && cheats[0]->GetName()=="First" && !cheats[0]->IsEnabled());
    assert(cheats[1]->GetName()=="Second" && cheats[1]->IsEnabled());
    puts("PASS ARM64 core fast-forward callback and native Gateway parser");
}
CPP
flags=(-O1 -ffunction-sections -fdata-sections -I"$src/core/externals/libretro-common/libretro-common/include")
aarch64-linux-gnu-gcc "${flags[@]}" -Istandalone/play-card -I"$td/../platforms/rgds" -I"$src/zest" -isystem "$src/mesa/include" \
    -isystem /usr/include -isystem /usr/include/libdrm -isystem /usr/include/freetype2 -c session.c
aarch64-linux-gnu-g++ "${flags[@]}" -std=c++20 -I"$td/include" -I"$src/core/src" test.cpp session.o -Wl,--gc-sections -ldl -o check
aarch64-linux-gnu-g++ -std=c++20 -O1 -I"$src/core/src" -I"$src/core/externals/fmt/include" standalone/play-card/test-keyboard.cpp -ldl -o keyboard-check
for f in azahar_libretro.so "${PEEL_TEST_SECOND_CORE:-azahar_vulkan_libretro.so}"; do
    echo "Checking $f"
    qemu-aarch64 -L /usr/aarch64-linux-gnu ./keyboard-check "$runtime/$f"
    qemu-aarch64 -L /usr/aarch64-linux-gnu ./check "$runtime/$f"
done
