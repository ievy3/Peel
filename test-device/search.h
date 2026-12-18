#pragma once
#include <set>
#include <codecvt>
#include <locale>

// Keep one key per Unicode character. Add a second index for Hangul initials.
struct TitleSearch {
    using U = std::u32string;
    static constexpr int columns=9, page=36;
    U alphabet=U"ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    vector<U> titles, initials;
    int cursor=0;
    static bool valid(char32_t c) { return c<=0x10FFFF && (c<0xD800 || c>0xDFFF); }
    // Never throws: code points that UTF-8 cannot carry are skipped.
    static string utf8(const U& text) {
        string out;
        for (char32_t c:text) {
            if (!valid(c)) continue;
            if (c<0x80) out+=char(c);
            else if (c<0x800) { out+=char(0xC0|c>>6); out+=char(0x80|(c&0x3F)); }
            else if (c<0x10000) { out+=char(0xE0|c>>12); out+=char(0x80|(c>>6&0x3F)); out+=char(0x80|(c&0x3F)); }
            else { out+=char(0xF0|c>>18); out+=char(0x80|(c>>12&0x3F)); out+=char(0x80|(c>>6&0x3F)); out+=char(0x80|(c&0x3F)); }
        }
        return out;
    }
    static U normalize(const string& name) {
        U out;
        for (auto c:rnds::utf8to32(name)) {
            if (!valid(c)) continue;  // lenient decoders can yield these from bad bytes
            if (c>=U'a' && c<=U'z') c-=32;
            if ((c>=U'A' && c<=U'Z') || (c>=U'0' && c<=U'9') || (c>=128 && c!=0x3000))
                out+=c;
        }
        return out;
    }
    TitleSearch()=default;
    // The cheat search holds no names: A-Z, 0-9 and the given characters, without a space key.
    explicit TitleSearch(const string& extra) {
        for (auto c:rnds::utf8to32(extra))
            if (valid(c) && c>=128 && c!=0x3000 && alphabet.find(c)==U::npos) alphabet+=c;
    }
    explicit TitleSearch(const vector<Item>& games) {
        std::set<char32_t> extra,hangul;
        for (const auto& game:games) {
            titles.push_back(normalize(game.title));
            U initial=titles.back();
            for (auto& c:initial) {
                if (c<128) continue;
                extra.insert(c);
                if (c>=0xac00 && c<=0xd7a3) {
                    c=U"ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ"[(c-0xac00)/588];
                    hangul.insert(c);
                }
            }
            initials.push_back(std::move(initial));
        }
        alphabet.append(hangul.begin(),hangul.end());
        for(auto c:extra) if(!hangul.count(c)) alphabet+=c;
    }
    bool match(int i,const U& q) const {
        return q.empty() || titles[i].find(q)!=U::npos || initials[i].find(q)!=U::npos;
    }
    int pages() const { return (int(alphabet.size())+page-1)/page; }
    void move(Key k) {
        int base=cursor/page*page;
        int n=std::min(page,int(alphabet.size())-base);
        int i=cursor-base;
        switch(k) {
            case Key::L: case Key::R:
                cursor=((cursor/page+pages()+(k==Key::R?1:-1))%pages())*page;
                return;
            case Key::LEFT: i=(i+n-1)%n; break;
            case Key::RIGHT: i=(i+1)%n; break;
            case Key::UP: i=i>=columns?i-columns:i+((n-1-i)/columns)*columns; break;
            case Key::DOWN: i=i+columns<n?i+columns:i%columns; break;
            default: return;
        }
        cursor=base+i;
    }
};
