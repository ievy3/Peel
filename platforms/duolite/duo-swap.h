// SPDX-License-Identifier: GPL-3.0-or-later
// The core's own swap moves both pictures inside one frame, where neither fits the panel it is
// cut out for. Trade the panels instead, as the menu option does, and keep the button from the core.
#pragma once
#define SWAP_BUTTON (1u<<14)
static int swap_button_down;
static void swap_button(int down) {
    if(down && !swap_button_down) {
        pthread_mutex_lock(&mx);
        want_swap=screens_swapped=!screens_swapped;
        pthread_mutex_unlock(&mx);
        touch_hold(); // A finger on either panel now points at another picture.
        say("Screens: %s",screens_swapped?"swapped":"normal");
    }
    swap_button_down=down;
}
