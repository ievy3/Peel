// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Compile-time directories. Save data must stay separate across app targets.
#ifdef PEEL_PATH_CONFIG
#include PEEL_PATH_CONFIG
#else
#define PEEL_DATA_ROOT "/data/peel"
#define PEEL_LEGACY_ROOT "/data/3ds-dev"
#define PEEL_APP_ROOT "/data/store/apps/peel3ds"
#endif
