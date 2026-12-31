// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum keyboard_action { KB_LETTER,KB_ERASE,KB_SHIFT,KB_LATIN,KB_HANGUL,KB_SYMBOLS,KB_ACCENTS,
                       KB_HANS,KB_HANT,KB_KANA,KB_SPACE,KB_ENTER,KB_BUTTON,KB_CANDIDATE,KB_PAGE,KB_LANGUAGE };
enum { KB_LANG_COUNT=6 };
enum keyboard_case { KB_LOWER, KB_ONCE, KB_LOCKED };
struct keyboard_key {
    int x,y,w,h,row,action,value;
    char label[72];
};
struct keyboard_view {
    int count,focus,mode,numeric,shift,used,limit,buttons,error_only;
    int picker,cursor,current;
    struct keyboard_key languages[KB_LANG_COUNT];
    char reading[24],page[32];
    char hint[272],tail[560],error[1056];
    struct keyboard_key keys[56];
};
typedef int (*mii_prompt)(const char* const* names,int count,int allow_cancel,unsigned initial);
int mii_choose(void* record,unsigned size,int cancel,unsigned initial,mii_prompt prompt);
int mii_register(const char* save,const char** note);
int keyboard_install(void* core);
int keyboard_pending(void);
void keyboard_name_start(int lang);
void keyboard_text_start(int lang,int limit,int numeric);
int keyboard_name_result(const char** text);
const struct keyboard_view* keyboard_display(int language);
int keyboard_input(uint16_t down,int tx,int ty);
int keyboard_cancel(void);
#ifdef __cplusplus
}
#endif
