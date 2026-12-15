// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include "keyboard.cpp"

static void tap(int action,int value=0) {
    const auto* view=keyboard_display(0);
    for(int i=0;i<view->count;i++) {
        auto& k=view->keys[i];
        if(k.action==action && k.value==value) {
            assert(keyboard_input(0,k.x+k.w/2,k.y+k.h/2));return;
        }
    }
    assert(false);
}
static void type(std::u32string_view keys) { for(auto c:keys)tap(KB_LETTER,c); }
static void press(int bits) { keyboard_display(0);assert(keyboard_input(bits,-1,-1)); }

static void language(int mode) {
    tap(KB_LANGUAGE);
    const auto* v=keyboard_display(0);
    assert(v->picker);
    for(auto& row:v->languages)if(GameKeyboard::languages[row.value].mode==mode){
        assert(keyboard_input(0,row.x+12,row.y+24));
        assert(!board->view.picker);return;
    }
    assert(false);
}
int main(int argc,char** argv) {
    unsetenv("PEEL_KEYBOARD_PREF");
    assert(argc==2);
    auto core=dlopen(argv[1],RTLD_NOW);
    if(!core){puts(dlerror());return 1;}
    auto ready=reinterpret_cast<bool (*)(const SoftwareKeyboard*)>(dlsym(core,"_ZNK8Frontend16SoftwareKeyboard9DataReadyEv"));
    auto receive=reinterpret_cast<const KeyboardData& (*)(SoftwareKeyboard*)>(dlsym(core,"_ZN8Frontend16SoftwareKeyboard11ReceiveDataEv"));
    assert(ready && receive && keyboard_install(core) && board.use_count()>1);
    SoftwareKeyboard* k=board.get();
    auto result=[&](int button,string text) {
        assert(!keyboard_pending() && ready(k));
        auto& d=receive(k);
        assert(!ready(k) && d.button==button && d.text==text);
    };
    KeyboardConfig c{};
    c.max_text_length=2;c.button_config=ButtonConfig::Dual;
    c.accept_mode=AcceptedInput::NotEmptyAndNotBlank;
    k->Execute(c);assert(keyboard_pending() && !ready(k));
    press(8);assert(keyboard_display(0)->error[0] && !ready(k));
    press(2);press(32);press(256);type(U"ㅎㅏㄴㄱㅡㄹ");assert(board->edit.text==U"한글");
    type(U"ㄴ");assert(keyboard_display(0)->error[0]);
    press(8);result(1,"한글");
    k->ShowError("Retry");k->Execute(c);assert(keyboard_display(0)->error[0]);
    press(1);press(8);result(1,"한그");
    k->Execute(c);language(KB_HANGUL);type(U"ㄱㅏㅂㅅㅏ");assert(board->edit.text==U"갑사");
    tap(KB_ERASE);press(8);result(1,"값");
    k->Execute(c);language(KB_HANGUL);type(U"ㄱㅗㅏ");press(8);result(1,"과");
    k->Execute(c);press(4);result(0,"");
    c.button_config=ButtonConfig::Single;c.max_text_length=8;
    c.filters={true,true,true,true,false,false};c.max_digits=1;
    k->Execute(c);assert(!keyboard_cancel());press(32);press(512);press(256);
    tap(KB_SYMBOLS);type(U"@%\\");language(KB_LATIN);type(U"13");language(KB_ACCENTS);type(U"é");
    press(8);result(0,"Q1é");
    c.type=KeyboardType::NumPad;c.button_config=ButtonConfig::Triple;
    c.button_text={"Back","Forgot","Done"};c.max_text_length=3;
    c.filters={};c.accept_mode=AcceptedInput::FixedLength;
    k->Execute(c);type(U"12");press(8);assert(!ready(k));
    type(U"3");tap(KB_BUTTON,2);result(2,"123");
    k->Execute(c);tap(KB_BUTTON,1);result(1,"");
    k->ShowError("Closed");assert(keyboard_display(0)->error_only);press(256);assert(!keyboard_pending());
    c.type=KeyboardType::Normal;c.button_config=ButtonConfig::None;c.multiline_mode=true;
    k->Execute(c);press(8);assert(!ready(k));type(U"a");tap(KB_ENTER);type(U"b");press(8);result(0,"a\nb");
    c={};c.max_text_length=2;c.button_config=ButtonConfig::Dual;c.accept_mode=AcceptedInput::NotEmpty;
    k->Execute(c);assert(!board->dict.mapped());language(KB_HANS);
    assert(board->dict.mapped());type(U"nihao");press(8);assert(!ready(k));
    assert(!strncmp(keyboard_display(0)->page,"ni   1/",7));
    tap(KB_CANDIDATE,0);press(512);press(8);result(1,"你好");assert(!board->dict.mapped());
    k->Execute(c);language(KB_HANS);type(U"zhong");tap(KB_SPACE);type(U"guo");press(512);press(8);result(1,"中国");
    k->Execute(c);language(KB_HANT);type(U"zhong");press(512);type(U"guo");tap(KB_CANDIDATE,0);press(8);result(1,"中國");
    k->Execute(c);language(KB_HANS);type(U"shi");press(2048);assert(board->page==1);
    press(1024);assert(!board->page);language(KB_HANT);tap(KB_CANDIDATE,1);press(8);result(1,"時");
    k->Execute(c);language(KB_HANS);type(U"lv");tap(KB_CANDIDATE,0);type(U"nv");tap(KB_CANDIDATE,0);
    type(U"a");assert(board->raw.empty());press(8);result(1,"绿女");
    k->Execute(c);language(KB_HANS);type(U"z");press(8);assert(!ready(k));press(1);language(KB_LATIN);
    assert(!board->dict.mapped());language(KB_HANS);type(U"shi");press(4);result(0,"");assert(!board->dict.mapped());
    k->Execute(c);language(KB_KANA);type(U"kyou");assert(board->raw=="kyo");press(8);result(1,"きょ");
    c.max_text_length=12;
    k->Execute(c);language(KB_KANA);type(U"konnichiha");press(8);result(1,"こんにちは");
    k->Execute(c);language(KB_KANA);type(U"pi-ru");press(512);press(8);result(1,"ピール");
    k->Execute(c);language(KB_KANA);type(U"gakkou");tap(KB_SPACE);tap(KB_SHIFT);
    type(U"nyan");press(8);result(1,"がっこうニャン");
    k->Execute(c);language(KB_KANA);type(U"sh");press(8);assert(!ready(k));press(1);type(U"hi");press(8);result(1,"し");
    k->Execute(c);press(512);type(U"1Ab");press(8);result(1,"1Ab");
    k->Execute(c);tap(KB_SHIFT);tap(KB_SHIFT);assert(board->view.shift==KB_LOCKED);
    type(U"PE");tap(KB_SYMBOLS);type(U"!");tap(KB_SYMBOLS);type(U"EL");
    press(512);type(U"a");press(8);result(1,"PE!ELa");
    k->Execute(c);press(512);press(512);type(U"ABC");press(1);type(U"D");press(8);result(1,"ABD");
    k->Execute(c);assert(board->view.shift==KB_LOWER);
    tap(KB_SHIFT);press(256);type(U"OK");tap(KB_SHIFT);type(U"a");press(8);result(1,"OKa");
    k->Execute(c);language(KB_ACCENTS);tap(KB_SHIFT);type(U"Éé");
    press(512);press(512);type(U"ÑÜ");language(KB_LATIN);type(U"a");press(8);result(1,"ÉéÑÜa");
    k->Execute(c);
    auto start=GameKeyboard::Clock::now();
    board->shift(start);board->shift(start+std::chrono::milliseconds(351));
    assert(board->view.shift==KB_LOWER);
    board->shift(start);board->shift(start+std::chrono::milliseconds(350));
    assert(board->view.shift==KB_LOCKED);press(512);
    press(512);press(32);press(512);assert(board->view.shift==KB_LOWER);
    language(KB_HANGUL);press(512);press(512);assert(!board->view.shift);
    language(KB_KANA);press(512);press(512);assert(!board->view.shift);
    press(4);result(0,"");
    puts("PASS ARM64 Shift one-shot, double tap, Caps Lock, timeout, symbols and layout isolation");
    // Recreate the frontend between prompts so persistence cannot pass on
    // the strength of the in-memory state alone.
    char pref[]="./lang-test-XXXXXX";
    int fd=mkstemp(pref);assert(fd>=0);close(fd);
    setenv("PEEL_KEYBOARD_PREF",pref,1);
    k->Execute(c);assert(keyboard_display(0)->mode==KB_LATIN);
    type(U"a");press(2);assert(board->view.picker && board->view.cursor==0);
    press(16);assert(board->view.cursor==5);press(32);press(32);assert(!keyboard_input(8,-1,-1));
    assert(board->view.picker && !ready(k));press(1);
    assert(!board->view.picker && board->edit.text==U"a");
    tap(KB_LANGUAGE);assert(keyboard_input(0,10,10));assert(!board->view.picker);
    press(2);press(32);press(256);assert(board->mode==KB_HANGUL);
    type(U"ㅎㅏㄴ");tap(KB_SYMBOLS);type(U"!");tap(KB_SYMBOLS);
    assert(board->mode==KB_HANGUL);press(8);result(1,"a한!");
    assert(keyboard_install(core));k=board.get();
    c.type=KeyboardType::NumPad;k->Execute(c);keyboard_display(0);
    assert(!keyboard_input(2,-1,-1));type(U"3");press(8);result(1,"3");
    c.type=KeyboardType::Normal;k->Execute(c);
    assert(keyboard_display(0)->mode==KB_HANGUL);
    language(KB_HANS);type(U"shi");press(2);press(1);
    assert(board->raw=="shi");language(KB_LATIN);
    assert(board->mode==KB_HANS && board->raw=="shi" && board->view.error[0]);
    press(512);tap(KB_SYMBOLS);press(8);result(1,"是");
    k->Execute(c);assert(board->mode==KB_HANS);
    language(KB_KANA);type(U"ka");press(512);tap(KB_SYMBOLS);tap(KB_SYMBOLS);
    assert(board->view.shift && board->mode==KB_KANA);type(U"na");press(8);result(1,"カナ");
    k->Execute(c);assert(board->mode==KB_KANA);press(4);result(0,"");
    fd=open(pref,O_WRONLY|O_TRUNC);assert(fd>=0 && write(fd,"garbage",7)==7);close(fd);
    k->Execute(c);assert(board->mode==KB_LATIN);press(4);result(0,"");
    unlink(pref);unsetenv("PEEL_KEYBOARD_PREF");
    puts("PASS ARM64 language menu, persistence after reinstall, symbols, numeric isolation and pending input");
    puts("PASS ARM64 pinyin forms, page keys, IME cleanup, kana composition, limits and cancellation");
    puts("PASS ARM64 SWKBD registration, pending, Hangul, touch, buttons, filters, retries and results");
}
