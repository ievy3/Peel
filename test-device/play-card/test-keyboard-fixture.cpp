// SPDX-License-Identifier: GPL-3.0-or-later
#include "keyboard.cpp"
extern "C" void keyboard_fixture(int layout) {
    if(layout<0){board.reset();return;}
    board=std::make_shared<GameKeyboard>();
    board->finish=[](Frontend::SoftwareKeyboard*,const std::string& s,uint8_t b) {
        return ((b==1 || b==0) && s=="Peelq") || (b==0 && s.empty()) ?
               Frontend::ValidationError::None : Frontend::ValidationError::CallbackFailed;
    };
    KeyboardConfig c{};
    c.max_text_length=layout==2?4:12;
    c.accept_mode=AcceptedInput::NotEmpty;
    c.button_config=layout==9?ButtonConfig::Single:ButtonConfig::Dual;
    if(layout==2)c.type=KeyboardType::NumPad;
    if(layout==1)c.hint_text="이름을 입력하세요";
    if(!layout)c.hint_text="Enter your name";
    board->Execute(c);
    if(layout==1) {
        board->mode=KB_HANGUL;
        for(auto c:std::u32string_view(U"ㄱㅠㄹㅂㅣㅊ"))board->insert(c);
        board->view.focus=32;
    } else if(!layout || layout==9) {
        for(auto c:std::u32string_view(U"Peel"))board->insert(c);
        board->view.focus=28;
    } else if(layout==8){
        c.hint_text="이름을 입력하세요";
        board->Execute(c);
        auto start=GameKeyboard::Clock::now();
        board->shift(start);board->shift(start+std::chrono::milliseconds(190));
        for(auto c:std::u32string_view(U"PEEL"))board->letter(c);
        board->view.focus=28;
    } else if(layout>=4){
        board->select_mode(layout==4?KB_HANS:layout==5?KB_HANT:KB_KANA);
        if(layout==4){board->insert(U'你');board->view.focus=1;}
        if(layout==5){board->insert(U'中');board->view.focus=1;}
        if(layout==7)board->shift();
        for(char c:std::string_view(layout==4?"hao":layout==5?"guo":layout==6?"konnichiha":"pi-ru"))
            board->letter(c);
    } else if(layout==3){
        board->mode=KB_SYMBOLS;
        board->warn(ValidationError::AtSignNotAllowed);
    }
}
