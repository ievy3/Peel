// SPDX-License-Identifier: GPL-3.0-or-later
// Linux host only. Run from the app root with runtime/pinyin.bin present.
#include <cassert>
#include <fstream>
#include "keyboard.cpp"
static int dictionary_rss(){
    std::ifstream maps("/proc/self/smaps");
    assert(maps);
    std::string line;
    while(std::getline(maps,line)) {
        if(!line.ends_with("/runtime/pinyin.bin"))continue;
        while(std::getline(maps,line))if(line.starts_with("Rss:"))return std::stoi(line.substr(4));
    }
    return -1;
}
int main(){
    board=std::make_shared<GameKeyboard>();
    board->finish=[](SoftwareKeyboard*,const string&,uint8_t){return ValidationError::None;};
    KeyboardConfig c{};c.max_text_length=8;c.button_config=ButtonConfig::Dual;
    int peak=0;
    assert(dictionary_rss()==-1);
    for(int i=0;i<100;i++){
        board->Execute(c);
        assert(dictionary_rss()==-1);
        board->select_mode(i%2?KB_HANS:KB_HANT);
        for(auto s:{"zhong","guo","shi","ni","hao","long","lv","zhang"}) {
            for(char ch:std::string_view(s))board->letter(ch);
            assert(keyboard_display(0)->keys[1].label[0]);
            board->pick(0);
        }
        int rss=dictionary_rss();assert(rss>0);
        peak=std::max(peak,rss);
        if(i%3==0){board->select_mode(KB_KANA);assert(dictionary_rss()==-1);}
        assert(board->submit(i%2));
        assert(dictionary_rss()==-1);
    }
    printf("PASS 100 keyboard cycles, max sampled pinyin map RSS %d KiB, no mapping after close\n",peak);
    Pinyin test;
    assert(!test.load("missing.bin"));
    char path[]="/tmp/peel-pinyin-XXXXXX";
    int fd=mkstemp(path);assert(fd>=0);
    assert(write(fd,"PY01bad index data of invalid size",32)==32);
    close(fd);
    assert(!test.load(path) && !test.mapped());
    unlink(path);
    puts("PASS absent and invalid pinyin data");
}
