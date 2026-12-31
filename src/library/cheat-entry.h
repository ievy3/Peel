// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct CheatEntry {
    bool open=false,naming=false,review=false,discard=false;
    int cursor=0,position=0;
    string name,code,fallback;
    void start(int ordinal) {
        *this=CheatEntry{};open=true;
        fallback="Code "+std::to_string(ordinal);
    }
    string label() const {return name.find_first_not_of(' ')==string::npos?fallback:name;}
    string keys() const {return naming?"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_":"0123456789ABCDEF";}
    int cols() const {return naming?10:8;}
    int pitch() const {return naming?57:88;}
    // Keys span the same 596 units as the buttons below them.
    int keyX(int col) const {return 22+col*601/cols();}
    int keyW(int col) const {return keyX(col+1)-keyX(col)-5;}
    int top() const {return naming?84:110;}
    int height() const {return naming?51:79;}
    bool valid() const {return !code.empty() && code.size()%16==0;}
    string line(int i) const {
        string s=code.substr(i*16,16);
        s.resize(16,'_');s.insert(8," ");
        return s;
    }
    bool press(Key k) {
        if(k==Key::MENU)k=Key::B;
        if(discard) {
            if(k==Key::A)open=false;
            if(k==Key::B)discard=false;
            return false;
        }
        if(review) {
            if(k==Key::B)review=false;
            if(k==Key::LEFT)k=Key::L; // a swipe
            if(k==Key::RIGHT)k=Key::R;
            if(k==Key::L || k==Key::R)position=std::clamp(position+(k==Key::L?-80:80),0,int(code.size()));
            return k==Key::A;
        }
        if(k==Key::B) {
            if(naming){naming=false;cursor=0;}
            else if(code.empty() && name.empty())open=false;
            else discard=true;
        } else if(k==Key::Y) {naming=!naming;cursor=0;}
        else if(k==Key::START) {
            if(naming){naming=false;cursor=0;}
            else if(valid())review=true;
        } else if(k==Key::X) {
            if(naming) {if(!name.empty())name.pop_back();}
            else if(position>0)code.erase(--position,1);
        } else if(k==Key::L || k==Key::R) {
            if(!naming)position=std::clamp(position+(k==Key::L?-1:1),0,int(code.size()));
        } else if(k==Key::A) {
            char c=keys()[cursor];
            if(naming) {if(name.size()<32)name+=c;}
            else if(code.size()<16*128)code.insert(position++,1,c);
        } else {
            int n=int(keys().size());
            int step=k==Key::UP?-cols():k==Key::DOWN?cols():k==Key::LEFT?-1:k==Key::RIGHT?1:0;
            cursor=(cursor+step+n)%n;
        }
        return false;
    }
    Key tap(int x,int y) {
        if(y>=416 && y<472) {
            if(x>=22 && x<166)return Key::B;
            if(x>=421 && x<618)return (review||discard)?Key::A:Key::START;
            if(!review&&!discard && x>=174 && x<290)return Key::X;
            if(!review&&!discard && x>=298 && x<413)return Key::Y;
        }
        if(review && !discard && y>=200 && y<260 && x>=22 && x<618)return x<320?Key::L:Key::R;
        if(review || discard)return Key::NONE;
        if(y>=325 && y<380 && !naming && x>=22 && x<618)return x<320?Key::L:Key::R;
        int col=cols()-1;
        while(col>0 && x<keyX(col))--col;
        if(x>=keyX(col) && x<keyX(col)+keyW(col) && y>=top() && y<top()+pitch()*(naming?4:2)
            && (y-top())%pitch()<height()) {
            int i=(y-top())/pitch()*cols()+col;
            if(i<int(keys().size())) {cursor=i;return Key::A;}
        }
        return Key::NONE;
    }
};
