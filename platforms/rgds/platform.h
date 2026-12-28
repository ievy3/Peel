// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#define PEEL_DATA_ROOT "/data/peel"
#define PEEL_LEGACY_ROOT "/data/3ds-dev"
#define PEEL_APP_ROOT "/data/store/apps/peel3ds"
#define PEEL_STICK_PAD "retrogame_joypad"
#define PEEL_MAX_SCALE 2
#define PEEL_UPDATES 1
#define PEEL_TITLE_DEFAULTS 1
#define PEEL_MII_SD2 1
#define PEEL_MII_HINT "SD2 / peel / mii /"
#define PEEL_SYSTEM_GPU 0
#define PEEL_REPORT_BOARD "rgds(?:-plus)?"
#define PEEL_GPU_KEY ""
#define PEEL_TRIM_BOARD "rgds-plus"
#define PEEL_REPEAT_PHASE 1.0625
#define PEEL_STICK_HEADER "../../platforms/rgds/rgds-stick.h"

#define PEEL_DRM_HEADER "rgds-drm.h"
#define PEEL_PANELS_HEADER "rgds-panels.h"
#define PEEL_PRESENT_HEADER "rgds-present.h"
#define PEEL_TOUCH_HEADER "rgds-touch.h"
#define PEEL_MENU_HEADER "rgds-menu.h"
#define PEEL_STORM_HEADER "rgds-storm.h"
#define PEEL_BOTTOM_BUS "fe5e0000.i2c"
#define PEEL_TOP_DEVICE(path, bottom) (!strstr((path), (bottom)))
#define PEEL_VK_SCANOUT_FB 1
