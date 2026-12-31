// SPDX-License-Identifier: GPL-3.0-or-later
#define platform_resume rgds_resume
#include "../rgds/rgds-menu.h"
#undef platform_resume
static void platform_resume(int src, int hires, int shown_once) {
    rgds_resume(src,hires,shown_once);
    kms_fences(src); // it may have drawn the panels again
}
