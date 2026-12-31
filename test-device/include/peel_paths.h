// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Standalone builds and host tests default to the original RG DS target.
#ifdef PEEL_PLATFORM_CONFIG
#include PEEL_PLATFORM_CONFIG
#else
#include "../../platforms/rgds/platform.h"
#endif

// The settings menu, readout labels and launcher support these ceilings.
#if PEEL_MAX_SCALE != 2 && PEEL_MAX_SCALE != 3 && PEEL_MAX_SCALE != 6
#error "Unsupported PEEL_MAX_SCALE"
#endif
