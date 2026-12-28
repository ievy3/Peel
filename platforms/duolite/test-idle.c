// SPDX-License-Identifier: GPL-3.0-or-later
#define PEEL_TOP_LIGHT "backlight"
#define PEEL_BOTTOM_LIGHT "serial0-0"
#define PEEL_BL_ROOT "lights"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "panel-light.h"
#include "duo-idle.h"
static void level(int v) { assert(idle_write(v)); }
static int now_at(void) { return light_get(1,"brightness"); }
int main(void) {
    struct idle_dim d={.seconds=60};
    level(100);
    idle_update(&d,0,10);
    idle_update(&d,0,69); assert(now_at()==100);
    idle_update(&d,0,70); assert(now_at()==25 && light_get(0,"brightness")==200);
    idle_update(&d,0,900); assert(now_at()==25);
    idle_update(&d,1,901); assert(now_at()==100);
    idle_update(&d,0,960); assert(now_at()==100);
    idle_update(&d,0,961); assert(now_at()==25);
    // A level chosen by the system while dimmed stays.
    level(80); idle_update(&d,1,970); assert(now_at()==80);
    // The lowest levels are left alone, and only one attempt is made per idle period.
    level(1); idle_update(&d,0,1100); assert(now_at()==1 && d.tried);
    d.seconds=0; level(100); idle_update(&d,1,1200); idle_update(&d,0,9000); assert(now_at()==100);
    // Peel's own adjustment, then dimmed: the journal still ends at the level before both.
    d.seconds=60; level(100); assert(light_change(1,1)==50);
    int own=now_at(); idle_update(&d,1,10000); idle_update(&d,0,10060); assert(now_at()==own/4);
    idle_update(&d,1,10061); assert(now_at()==own);
    if(getenv("LEAVE_DIM")) { idle_update(&d,0,10121); assert(now_at()==own/4); }
    // Without a journal nothing is dimmed.
    else { unsetenv("PEEL_LIGHT_RESTORE"); idle_update(&d,0,10200); assert(now_at()==own); }
    puts("PASS idle dimming, wake, system level and journal");
}
