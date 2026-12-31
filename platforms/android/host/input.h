// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
bool input_start(const char *run);
void input_key(int code, bool pressed);
void input_axes(int first, int x, int y);
void input_touch(bool pressed, float x, float y);
void input_release();
