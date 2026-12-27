// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// One version header followed by a category, four titles and four details per row.
// The installed file and the optional preview at the release tag use the same format.
struct ReleaseNotes {
    static constexpr int pageSize=4, top=77, pitch=81, height=71;
    static constexpr size_t maxBytes=16384;
    struct Entry {
        string kind;
        std::array<string,4> title, detail;
    };
    vector<Entry> items;
    string tag;
    int selected=0;

    static ReleaseNotes parse(const string& data,const string& version) {
        if (data.empty() || data.size()>maxBytes || version.empty()) return {};
        for (unsigned char c:data)
            if ((c<32 && c!='\t' && c!='\n' && c!='\r') || c==127) return {};
        std::istringstream stream(data);
        string line;
        auto readLine=[&]() {
            if (!std::getline(stream,line)) return false;
            if (!line.empty() && line.back()=='\r') line.pop_back();
            return !line.empty() && line.find('\r')==string::npos;
        };
        if (!readLine() || line!=version) return {};
        ReleaseNotes result;
        result.tag=version;
        while (stream.peek()!=EOF) {
            if (!readLine() || result.items.size()>=24) return {};
            std::istringstream fields(line);
            Entry e;
            std::getline(fields,e.kind,'\t');
            if (e.kind!="new" && e.kind!="fix" && e.kind!="change" && e.kind!="ui") return {};
            for (auto& s:e.title)
                if (!std::getline(fields,s,'\t') || s.empty() || s.size()>128) return {};
            for (auto& s:e.detail)
                if (!std::getline(fields,s,'\t') || s.empty() || s.size()>=HELP_BYTES) return {};
            if (!fields.eof()) return {};
            result.items.push_back(std::move(e));
        }
        return result.items.empty()?ReleaseNotes{}:result;
    }
    static ReleaseNotes installed(string version) {
        for (string suffix:{"+local","-dev"})
            if (version.size()>=suffix.size() && version.compare(version.size()-suffix.size(),suffix.size(),suffix)==0)
                version.resize(version.size()-suffix.size());
        std::ifstream f("runtime/whats-new.tsv",std::ios::binary);
        if (!f) return {};
        string data(maxBytes+1,'\0');
        f.read(data.data(),data.size());
        data.resize(f.gcount());
        return parse(data,version);
    }
    int first() const {return selected/pageSize*pageSize;}
    void move(Key k) {
        int count=int(items.size());
        if (!count) return;
        if (k==Key::DOWN || k==Key::UP) selected=(selected+count+(k==Key::UP?-1:1))%count;
        if (k==Key::LEFT || k==Key::RIGHT)
            selected=std::clamp(selected+(k==Key::LEFT?-pageSize:pageSize),0,count-1);
    }
    void tap(int x,int y) {
        if (x<22 || x>=618 || y<top || y>=top+pageSize*pitch || (y-top)%pitch>=height) return;
        int i=first()+(y-top)/pitch;
        if (i<int(items.size())) selected=i;
    }
};
