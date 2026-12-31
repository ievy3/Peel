// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
bool input_start(const char *run, bool library); // the library has an upper touchscreen as well
void input_key(int code, bool pressed);
void input_axes(int first, int x, int y);
void input_touch(int panel, bool pressed, float x, float y);
void input_wake();
bool input_upper(); // is there an upper touchscreen?
void input_release();
