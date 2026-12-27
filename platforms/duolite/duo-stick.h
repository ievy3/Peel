// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The launcher checks the board, including device-tree-only boots.
#ifdef __cplusplus
static constexpr int stick_board() { return STICK_DUAL; }
#else
static inline int stick_board(void) { return STICK_DUAL; }
#endif
