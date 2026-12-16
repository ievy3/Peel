// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "play-card/lab.h"
// Only the three GLES cache locations owned by this core. Never walk Mesa or saves.
struct TitleCache {
    struct File {
        fs::path path;
        struct stat stamp{};
        bool compiled;
        bool same(const File& b) const {
            return path==b.path && stamp.st_dev==b.stamp.st_dev && stamp.st_ino==b.stamp.st_ino &&
                stamp.st_size==b.stamp.st_size && stamp.st_mtim.tv_sec==b.stamp.st_mtim.tv_sec &&
                stamp.st_mtim.tv_nsec==b.stamp.st_mtim.tv_nsec;
        }
    };
    string id;
    vector<File> files, pending;
    bool valid=false;
    static bool safeDir(fs::path dir) {
        for(;dir.has_relative_path();dir=dir.parent_path())
            if(!peel::graphics::Folder(dir))return false;
        return true;
    }
    static bool title(const string& s) {
        return s.size()==16 && s.find_first_not_of("0123456789ABCDEF")==string::npos &&
               s!="0000000000000000";
    }
    void scan(const string& game) {
        id=game; files.clear(); valid=false;
        if(!title(id))return;
        std::error_code ec;
        fs::path dir=fs::is_directory("/data/3ds-dev/save",ec)?"/data/3ds-dev/save":"/data/peel/save";
        for(string sub:{"transferable","precompiled/conventional","precompiled/separable"}) {
            auto root=dir/"Azahar/shaders/opengl"/sub;
            if(!safeDir(root))continue;
            fs::directory_iterator it(root,ec),end;
            if(ec)return;
            for(;it!=end;it.increment(ec)) {
                auto p=it->path();
                if(p.extension()!=".bin" || !title(p.stem().string()))continue;
                struct stat st{};
                if(!lstat(p.c_str(),&st) && S_ISREG(st.st_mode) && st.st_nlink==1)
                    files.push_back({p,st,sub!="transferable"});
            }
            if(ec)return;
        }
        valid=true;
    }
    bool matches(const File& f,int action) const {
        if(action==2)return f.compiled && f.stamp.st_mtime>0 && difftime(time(nullptr),f.stamp.st_mtime)>90*86400;
        return (action==1 || f.compiled) && f.path.stem()==id;
    }
    string size(int action) const {
        if(!valid)return "—";
        uint64_t bytes=0;
        for(const auto& f:files)if(matches(f,action))bytes+=f.stamp.st_size;
        char s[64];
        if(bytes<1048576)snprintf(s,sizeof s,"%llu KiB",(unsigned long long)((bytes+1023)/1024));
        else snprintf(s,sizeof s,"%.1f MiB",bytes/1048576.);
        return s;
    }
    bool arm(int action) {
        pending.clear();
        if(valid)for(const auto& f:files)if(matches(f,action))pending.push_back(f);
        return !pending.empty();
    }
    bool erase(int action) {
        auto targets=std::move(pending);
        pending.clear();
        if(targets.empty())return false;
        scan(id);
        if(!valid)return false;
        for(const auto& f:targets)
            if(std::none_of(files.begin(),files.end(),[&](const File& b){return f.same(b) && matches(b,action);}))
                return false;
        bool ok=true;
        for(const auto& f:targets) {
            File current=f;
            if(!safeDir(f.path.parent_path()) || lstat(f.path.c_str(),&current.stamp) ||
               !current.same(f) || unlink(f.path.c_str())){ok=false;break;}
        }
        scan(id);
        return ok;
    }
};
struct SessionTools {
    enum Page {Closed,Desk,Cache,Continue,Recovery,Overrides} page=Closed;
    int row=0,notice=0,reason=0,retry=0;
    bool armed=false,load=false,compatible=false;
    slot_info quick{};
    TitleCache cache;
    void show(Page p,int selected=0) {page=p;row=selected;notice=0;armed=false;cache.pending.clear();}
    struct Override {string key,label,value,base;};
    vector<Override> changes;
    int count() const {return page==Overrides?int(changes.size()):page==Cache?3:page==Continue?2:5;}
    static bool enabled(const peel::Preferences& p) {
        auto it=p.game.find("peel_quick_resume");
        return it!=p.game.end() && it->second=="on";
    }
    static bool write(peel::Preferences& p,peel::Values next) {
        if(peel::read(p.path)!=p.game || !peel::save(p.path,next))return false;
        p.game=std::move(next);return true;
    }
    static bool toggle(peel::Preferences& p) {
        auto next=p.game;
        if(enabled(p))next.erase("peel_quick_resume");else next["peel_quick_resume"]="on";
        return write(p,std::move(next));
    }
    bool findQuick(const slot_set& slots,const peel::Preferences& p) {
        unsigned mode=peel::lab::scaleReady(p)?peel::lab::scaleMode(p):0;
        compatible=false;
        for(unsigned i=0;i<3;++i) {
            if(!slot_quick_info(&quick,&slots,(mode+i)%3) || !quick.bytes)continue;
            slot_picture pic{};
            compatible=i==0 && slot_picture_read(&quick,&pic) && pic.mode==mode;
            return true;
        }
        return false;
    }
};
