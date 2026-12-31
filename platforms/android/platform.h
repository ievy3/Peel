// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// stage.py replaces the PEEL_RUN/BananaOS paths in the staged copy of the sources. These are the rest.
#define PEEL_DATA_ROOT "/storage/emulated/0/Peel"
#define PEEL_LEGACY_ROOT "/storage/emulated/0/Peel/legacy"
#define PEEL_APP_ROOT "/data/data/io.github.ievy3.peel/files/app"
#define PEEL_STICK_PAD "Peel Android Gamepad"
#define PEEL_MAX_SCALE 6
#define PEEL_UPDATES 0
#define PEEL_UPDATE_PAGE "github.com/ievy3/Peel/releases"
#define PEEL_LICENSES "APK  /  assets  /  app  /  runtime  /  licenses"
#define PEEL_TOP_SIZE(w, h) kms_upper((w), (h)) // host/kms.h: the library fills the window and is touched everywhere
#define PEEL_NO_DIAGNOSTICS // the report needs Python
#define PEEL_TITLE_DEFAULTS 0
#define PEEL_MII_SD2 0
#define PEEL_MII_HINT "Peel / mii /"
#define PEEL_SYSTEM_GPU 1
#define PEEL_REPORT_BOARD "android"
#define PEEL_GPU_KEY "android"
#define PEEL_TRIM_BOARD ""
#define PEEL_REPEAT_PHASE 0.375
#define PEEL_STICK_HEADER "android-stick.h"
#define PEEL_BUNDLED_FONT_FALLBACK
#define PEEL_AUDIO_PREROLL
#define PEEL_BOTTOM_BUS "fe5e0000.i2c"
#define PEEL_TOP_DEVICE(path, bottom) (!strstr((path), (bottom)))

#define PEEL_DRM_HEADER "android-drm.h"
#define PEEL_PANELS_HEADER "android-panels.h"
#define PEEL_PRESENT_HEADER "../rgds/rgds-present.h"
#define PEEL_TOUCH_HEADER "../rgds/rgds-touch.h"
#define PEEL_MENU_HEADER "android-menu.h"
#define PEEL_VK_SCANOUT_FB 1
#define PEEL_HUD_ON_PICTURE // a band above the game would shrink it: the window is not as tall as the panels
#define PEEL_VK_IMAGE_BUFFERS
#define PEEL_NO_RECORDING // it needs the video encoder of the RK3568
#define PEEL_REGION_BEGIN region_begin // android-panels.h
#define PEEL_REGION_END region_end
#define PEEL_CRASHED(number) peel_crashed(number) // host/compat.h
