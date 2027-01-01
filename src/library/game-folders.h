// SPDX-License-Identifier: GPL-3.0-or-later
// Included in library.cpp on a platform with PEEL_GAME_FOLDERS: a text file with one full path on each line.
// These folders are read besides roms/3ds.
#pragma once
#include <climits>
#include <set>

class GameFolders {
    static constexpr int most=30000; // files and folders in one added folder
    vector<Item>& games;
    std::set<string> found;
    string report; // for the app, one line each: card or own, state, number of game files, path
    int left=0, count=0;
    bool part=false;

    static bool game(const fs::path& file) {
        const string ext=file.extension();
        for(auto e:{".3ds",".cci",".cxi",".3dsx",".zcci",".cia"})if(!strcasecmp(ext.c_str(),e))return true;
        return false;
    }
    // The same rules as scan(), but one folder that cannot be read does not end the others, and it is told.
    // real is dir without links, source the text in front of the rest of the path.
    bool walk(const fs::path& dir,const fs::path& real,const string& source,int depth) {
        std::error_code ec;
        fs::directory_iterator it(dir,ec),end;
        if(ec)return false;
        for(;!ec && it!=end;it.increment(ec)) {
            if(--left<0) {part=true;return true;}
            const auto name=it->path().filename();
            std::error_code e;
            if(name.string().front()=='.' || it->is_symlink(e))continue;
            if(it->is_directory(e)) {
                // Android keeps the private files of its apps there.
                if(!depth && name=="Android" && fs::exists(dir/name/"data",e))continue;
                if(depth<7 && !walk(dir/name,real/name,source+name.string()+"/",depth+1))part=true;
            } else if(it->is_regular_file(e) && game(name)) {
                ++count;
                if(found.insert((real/name).string()).second)
                    games.push_back({dir/name,name.stem(),source+name.string()});
            }
        }
        if(ec)part=true;
        return true;
    }
    void done(const char* kind,const char* state,const string& path) {
        if(strcmp(state,"ok") && strcmp(state,"none"))incomplete=true;
        report+=string(kind)+" "+state+" "+std::to_string(count)+" "+path+"\n";
        fprintf(stderr,"Game folder: %s, %d files\n",state,count);
    }
public:
    inline static bool incomplete=false; // a folder is missing or was not read to its end

    explicit GameFolders(vector<Item>& items):games(items) {incomplete=false;}
    // roms/3ds of a card. It need not exist.
    void card(const fs::path& root,const string& name) {
        std::error_code ec;
        const auto real=fs::canonical(root,ec);
        left=INT_MAX;count=0;part=false;
        if(ec) {done("card","none",root.string());return;}
        const bool opened=walk(root,real,name+"  /  ",0);
        done("card",!opened?"unread":part?"part":"ok",root.string());
    }
    // Settings and saved states belong to the text of the path, so only the one without links is used.
    void added() {
        std::ifstream in(PEEL_GAME_FOLDERS);
        for(string line;std::getline(in,line);) {
            if(!line.empty() && line.back()=='\r')line.pop_back();
            if(line.empty() || line[0]!='/')continue;
            std::error_code ec;
            const auto real=fs::canonical(line,ec);
            left=most;count=0;part=false;
            if(ec || !fs::is_directory(real,ec)) {done("own","missing",line);continue;}
            const bool opened=walk(real,real,real==real.root_path()?"/":real.string()+"/",0);
            done("own",!opened?"unread":part?"part":"ok",line);
        }
        PEEL_FOLDERS_SCANNED(report.c_str());
    }

    // The source of a game in an added folder is its full path. All others begin with "SD " or are built in.
    static bool own(const string& source) {return !source.empty() && source[0]=='/';}
    // Its folder as the player knows it, without Android's name for the internal storage.
    static string folder(const string& source) {
        const string parent=fs::path(source).parent_path(),base=fs::path(PEEL_DATA_ROOT).parent_path().string()+"/";
        return parent.compare(0,base.size(),base)?parent:parent.substr(base.size());
    }
};
