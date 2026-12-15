// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <string_view>

namespace peel::typing {
struct Kana {
    std::u32string text;
    bool complete=true;
};
// Preserve the romaji until confirmation, so Backspace reverses even a
// contracted syllable or a doubled consonant one keystroke at a time.
inline Kana convert_kana(std::string_view s,bool katakana) {
    using namespace std::literals;
    struct Row {std::string_view prefix;std::u32string_view vowels;};
    static constexpr Row rows[]={
        {"",U"あいうえお"},{"k",U"かきくけこ"},{"g",U"がぎぐげご"},
        {"s",U"さしすせそ"},{"z",U"ざじずぜぞ"},{"t",U"たちつてと"},
        {"d",U"だぢづでど"},{"n",U"なにぬねの"},{"h",U"はひふへほ"},
        {"b",U"ばびぶべぼ"},{"p",U"ぱぴぷぺぽ"},{"m",U"まみむめも"},
        {"y",U"やいゆえよ"},{"r",U"らりるれろ"},{"w",U"わゐうゑを"},
        {"x",U"ぁぃぅぇぉ"},{"l",U"ぁぃぅぇぉ"}
    };
    struct Pairing {std::string_view key;std::u32string_view kana;};
    static constexpr Pairing extra[]={
        {"xtsu",U"っ"},{"ltsu",U"っ"},{"xtu",U"っ"},{"ltu",U"っ"},
        {"shi",U"し"},{"chi",U"ち"},{"tsu",U"つ"},{"fu",U"ふ"},{"ji",U"じ"},
        {"she",U"しぇ"},{"che",U"ちぇ"},{"je",U"じぇ"},{"ti",U"ち"},
        {"fa",U"ふぁ"},{"fi",U"ふぃ"},{"fe",U"ふぇ"},{"fo",U"ふぉ"},
        {"va",U"ゔぁ"},{"vi",U"ゔぃ"},{"vu",U"ゔ"},{"ve",U"ゔぇ"},{"vo",U"ゔぉ"},
        {"thi",U"てぃ"},{"dhi",U"でぃ"},{"tu",U"つ"},{"twu",U"とぅ"},
        {"wi",U"うぃ"},{"we",U"うぇ"},{"ye",U"いぇ"},{"wo",U"を"},
        {"tsa",U"つぁ"},{"tsi",U"つぃ"},{"tse",U"つぇ"},{"tso",U"つぉ"}
    };
    static constexpr Pairing glide[]={
        {"ky",U"き"},{"gy",U"ぎ"},{"sh",U"し"},{"sy",U"し"},{"jy",U"じ"},
        {"zy",U"じ"},{"j",U"じ"},{"ch",U"ち"},{"cy",U"ち"},{"ty",U"ち"},
        {"dy",U"ぢ"},{"ny",U"に"},{"hy",U"ひ"},{"by",U"び"},{"py",U"ぴ"},
        {"my",U"み"},{"ry",U"り"},{"xy",U""},{"ly",U""}
    };
    Kana out;
    constexpr auto vowels="aiueo"sv;
    while(!s.empty()){
        if(s[0]=='-'){out.text+=U'ー';s.remove_prefix(1);continue;}
        if(s[0]=='n' && (s.size()==1 || s[1]=='\'' ||
           (s[1]!='y' && vowels.find(s[1])==s.npos))) {
            out.text+=U'ん';
            bool pair=s.starts_with("n'") || (s.starts_with("nn") &&
                (s.size()==2 || (s[2]!='y' && vowels.find(s[2])==s.npos)));
            s.remove_prefix(pair?2:1);continue;
        }
        if(s.size()>1 && ((s[0]==s[1] && s[0]>='a' && s[0]<='z' &&
                           vowels.find(s[0])==s.npos) || s.starts_with("tch"))) {
            out.text+=U'っ';s.remove_prefix(1);continue;
        }
        size_t used=0;
        for(auto p:extra)if(s.starts_with(p.key)){
            out.text+=p.kana;used=p.key.size();break;
        }
        if(!used)for(auto p:glide)if(s.size()>p.key.size() && s.starts_with(p.key)){
            auto i="auo"sv.find(s[p.key.size()]);
            if(i==s.npos)continue;
            out.text+=p.kana;out.text+=U"ゃゅょ"[i];used=p.key.size()+1;break;
        }
        if(!used)for(auto row:rows)if(s.size()>row.prefix.size() && s.starts_with(row.prefix)) {
            auto i=vowels.find(s[row.prefix.size()]);
            if(i==vowels.npos)continue;
            out.text+=row.vowels[i];used=row.prefix.size()+1;break;
        }
        if(!used) {
            out.complete=false;
            for(auto c:s)out.text+=c;
            break;
        }
        s.remove_prefix(used);
    }
    if(katakana)for(auto& c:out.text)if(c>=U'ぁ' && c<=U'ゖ')c+=0x60;
    return out;
}
}
