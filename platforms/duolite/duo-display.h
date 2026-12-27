// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#define PEEL_DRM_HEADER "duo-drm.h"
#define PEEL_PANELS_HEADER "duo-output.h"
#define PEEL_PRESENT_HEADER "duo-present.h"
#define PEEL_TOUCH_HEADER "duo-touch.h"
#define PEEL_MENU_HEADER "duo-menu.h"
#define PEEL_MENU_STAGING 1
#define PEEL_BOTTOM_BUS "4c80000.i2c"
#define PEEL_TOP_DEVICE(path, bottom) strstr((path),envs("BANANA_TOUCH_TOP","4a88000.i2c"))
// The Vulkan decoder writes an intermediate image. Only the converted
// XRGB pair is registered with KMS, so XBGR scanout is unnecessary.
#define PEEL_VK_SCANOUT_FB 0
