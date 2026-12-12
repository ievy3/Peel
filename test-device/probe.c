#include <3ds.h>
#include <stdio.h>

int main(void) {
    gfxInitDefault();
    PrintConsole top, bottom;
    consoleInit(GFX_TOP, &top);
    consoleInit(GFX_BOTTOM, &bottom);
    consoleSelect(&top);
    printf("Peel 3DS - upper screen\n\nPress A to test the button.\n");
    consoleSelect(&bottom);
    printf("Peel 3DS - lower screen\n\nTouch this screen to see coordinates.\n");
    unsigned presses = 0;
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_A) {
            consoleSelect(&top);
            printf("\x1b[5;1HA presses: %u", ++presses);
        }
        if (hidKeysHeld() & KEY_TOUCH) {
            touchPosition pos;
            hidTouchRead(&pos);
            consoleSelect(&bottom);
            printf("\x1b[5;1HTouch: %3u, %3u", (unsigned)pos.px, (unsigned)pos.py);
        }
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }
    gfxExit();
    return 0;
}
