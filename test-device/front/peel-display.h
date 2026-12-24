// SPDX-License-Identifier: GPL-3.0-or-later
// The frontend owns emulation and the presenter thread. Select the files
// implementing the panel operations here. Unconfigured builds stay on RG DS.
#pragma once
#ifdef PEEL_DISPLAY_CONFIG
#include PEEL_DISPLAY_CONFIG
#else
#define PEEL_DRM_HEADER "rgds-drm.h"
#define PEEL_PANELS_HEADER "rgds-panels.h"
#define PEEL_PRESENT_HEADER "rgds-present.h"
#define PEEL_TOUCH_HEADER "rgds-touch.h"
#define PEEL_MENU_HEADER "rgds-menu.h"
#define PEEL_BOTTOM_BUS "fe5e0000.i2c"
#define PEEL_TOP_DEVICE(path, bottom) (!strstr((path), (bottom)))
#define PEEL_VK_SCANOUT_FB 1
#endif
