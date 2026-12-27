// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>

namespace peel::typing {
inline void utf8(std::string& out,char32_t c) {
    // The on-screen keys and all modern Hangul syllables are in the BMP.
    if(c<128)out+=char(c);
    else {
        if(c>=2048) {
            out+=char(224|(c>>12));
            out+=char(128|((c>>6)&63));
        } else out+=char(192|(c>>6));
        out+=char(128|(c&63));
    }
}
inline std::string encode(std::u32string_view s) {
    std::string out;
    for(auto c:s)utf8(out,c);
    return out;
}
constexpr std::u32string_view leads=U"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ";
constexpr std::u32string_view vowels=U"ㅏㅐㅑㅒㅓㅔㅕㅖㅗㅘㅙㅚㅛㅜㅝㅞㅟㅠㅡㅢㅣ";
constexpr std::u32string_view tails=U" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ";
struct Pair {char32_t a,b,result;};
constexpr Pair joined[]={
    {U'ㅗ',U'ㅏ',U'ㅘ'},{U'ㅗ',U'ㅐ',U'ㅙ'},{U'ㅗ',U'ㅣ',U'ㅚ'},
    {U'ㅜ',U'ㅓ',U'ㅝ'},{U'ㅜ',U'ㅔ',U'ㅞ'},{U'ㅜ',U'ㅣ',U'ㅟ'},{U'ㅡ',U'ㅣ',U'ㅢ'},
    {U'ㄱ',U'ㅅ',U'ㄳ'},{U'ㄴ',U'ㅈ',U'ㄵ'},{U'ㄴ',U'ㅎ',U'ㄶ'},
    {U'ㄹ',U'ㄱ',U'ㄺ'},{U'ㄹ',U'ㅁ',U'ㄻ'},{U'ㄹ',U'ㅂ',U'ㄼ'},
    {U'ㄹ',U'ㅅ',U'ㄽ'},{U'ㄹ',U'ㅌ',U'ㄾ'},{U'ㄹ',U'ㅍ',U'ㄿ'},
    {U'ㄹ',U'ㅎ',U'ㅀ'},{U'ㅂ',U'ㅅ',U'ㅄ'}
};
inline char32_t join(char32_t a,char32_t b) {
    for(auto p:joined)if(a==p.a && b==p.b)return p.result;
    return 0;
}
inline char32_t syllable(size_t lead,size_t mid) {
    return 0xac00+(lead*21+mid)*28;
}
struct Editor {
    std::u32string text;
    struct Step {size_t size;char32_t last;};
    std::vector<Step> history;
    void erase() {
        if(history.empty())return;
        auto prev=history.back();history.pop_back();
        text.resize(prev.size);
        if(prev.size)text.back()=prev.last;
    }
    void compose(char32_t c) {
        using S=std::u32string_view;
        if(text.empty() || c<U'ㄱ' || c>U'ㅣ'){text+=c;return;}
        auto& last=text.back();
        auto vowel=vowels.find(c);
        if(last<0xac00 || last>0xd7a3) {
            auto lead=leads.find(last);
            if(lead!=S::npos && vowel!=S::npos)last=syllable(lead,vowel);
            else if(auto merged=join(last,c);merged && vowel!=S::npos)last=merged;
            else text+=c;
            return;
        }
        size_t end=(last-0xac00)%28;
        if(vowel!=S::npos) {
            if(end) {
                // A following vowel moves only the last consonant to the new syllable.
                auto next=tails[end];
                last-=end;
                for(auto p:joined)if(next==p.result){last+=tails.find(p.a);next=p.b;break;}
                text+=syllable(leads.find(next),vowel);
                return;
            }
            size_t mid=((last-0xac00)/28)%21;
            if(auto merged=join(vowels[mid],c)) {
                last=last-mid*28+vowels.find(merged)*28;
                return;
            }
        } else {
            auto newEnd=tails.find(end?join(tails[end],c):c);
            if(newEnd!=S::npos){last=last-end+newEnd;return;}
        }
        text+=c;
    }
    bool add(char32_t c,size_t limit) {
        history.push_back({text.size(),text.empty()?0:text.back()});
        compose(c);
        if(text.size()>limit){erase();return false;}
        return true;
    }
};
}
