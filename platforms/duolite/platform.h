// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#define PEEL_DATA_ROOT "/data/peel-duolite"
#define PEEL_LEGACY_ROOT "/data/peel-duolite/legacy"
#define PEEL_APP_ROOT "/data/store/apps/peel-duolite"
#define PEEL_STICK_PAD "Retroid Pocket Duo Lite Gamepad"
#define PEEL_MAX_SCALE 3
#define PEEL_UPDATES 0
#define PEEL_TITLE_DEFAULTS 0
#define PEEL_MII_SD2 0
#define PEEL_MII_HINT "SD / peel-duolite / mii /"
#define PEEL_SYSTEM_GPU 1
#define PEEL_REPORT_BOARD "duolite"
#define PEEL_GPU_KEY "system-turnip"
#define PEEL_TRIM_BOARD ""
#define PEEL_REPEAT_PHASE 0.375
#define PEEL_STICK_HEADER "duo-stick.h"
#define PEEL_LIBRARY_TEST_HEADER "library-test.h"
#define PEEL_BUNDLED_FONT_FALLBACK
#define PEEL_SAMPLE_PANEL_TEXTURE
#define PEEL_PRESENTER_CADENCE "PEEL_DUO_CADENCE"
#define PEEL_ASYNC_COMPOSITOR duo_gpu
#define PEEL_AUDIO_PREROLL
#define PEEL_TOP_WIDTH(display) (display).width(0)
#define PEEL_TOP_LIGHT "backlight"
#define PEEL_BOTTOM_LIGHT "serial0-0"
#define PEEL_IDLE_HEADER "duo-idle.h"
#define PEEL_SWAP_HEADER "duo-swap.h"
#define PEEL_GPU_LOG_PREFIX "DuoGL "

#include "duo-display.h"
