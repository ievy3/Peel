// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "include/peel_paths.h"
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
    // The core names its files "<TITLE><suffix>.bin", "<TITLE><suffix>.use" and
    // "<TITLE><suffix>.use.new", where the suffix is empty or a list of option tags
    // such as "-hostdepth-blacktev". Returns the title, or "" for any other name.
    static string owner(const string& name) {
        for(string end:{".bin",".use",".use.new"}) {
            if(name.size()<16+end.size() || name.compare(name.size()-end.size(),end.size(),end))continue;
            string head=name.substr(0,16),tail=name.substr(16,name.size()-16-end.size());
            if(title(head) && (tail.empty() || (tail[0]=='-' &&
               tail.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-")==string::npos)))
                return head;
        }
        return "";
    }
    void scan(const string& game) {
        id=game; files.clear(); valid=false;
        if(!title(id))return;
        std::error_code ec;
        fs::path dir=fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save";
        for(string sub:{"transferable","precompiled/conventional","precompiled/separable"}) {
            auto root=dir/"Azahar/shaders/opengl"/sub;
            if(!safeDir(root))continue;
            fs::directory_iterator it(root,ec),end;
            if(ec)return;
            for(;it!=end;it.increment(ec)) {
                auto p=it->path();
                if(owner(p.filename().string()).empty())continue;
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
        return (action==1 || f.compiled) && owner(f.path.filename().string())==id;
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
    bool previous=false,review=false,successfulTrial=false;
    bool rendererTried=false; // the other API failed as well
    peel::Values recovered;
    static constexpr int fields[]={0,1,2,3,5,6,7,8,9,13,14,15,16,17,peel::halfRow,peel::gpuRow,peel::rendererRow,DISPLAY_VERT,DISPLAY_LOOKAHEAD,DISPLAY_SCALING,DISPLAY_LATENCY,DISPLAY_VK_DRIVER,DISPLAY_SLIDER,DISPLAY_TIMING
#ifdef PEEL_IDLE_HEADER
        ,DISPLAY_IDLE
#endif
    };
    static fs::path checkpoint(const peel::Preferences& p) {
        return fs::path(p.path).replace_extension(".good");
    }
    static peel::Values effective(const peel::Preferences& p) {
        peel::Values data;
        for(int i:fields) {
            auto& o=peel::options[i];
            data[o.key]=o.choices[p.index(i,true)].value;
        }
        data["peel_dynamic_scale"]=peel::lab::scaleMode(p)==1?"bottom":peel::lab::scaleMode(p)==2?"dual":"off";
        data["peel_bottom_min"]=peel::options[0].choices[peel::lab::bottomMinimum(p)].value;
        data["peel_top_min"]=peel::options[0].choices[peel::lab::topMinimum(p)].value;
        data[peel::GameFonts::key]=peel::GameFonts::selected(p);
        data[peel::plugin::key]=peel::plugin::selected(p);
        return data;
    }
    static bool remember(const peel::Preferences& p) {
        // Values built from an unreadable file are fallbacks. Never record them as known good.
        if(!p.gameReadable || !p.globalReadable) return false;
        auto data=effective(p);
        return peel::unchanged(checkpoint(p),data) || peel::save(checkpoint(p),data);
    }
    // The API that the launch which just failed did not ask for.
    static int otherRenderer(const peel::Preferences& p) {
        return p.index(peel::rendererRow,true)?0:1;
    }
    // Vulkan stopped in the frontend or the core. The same game may run on OpenGL.
    bool suggestsOther(const peel::Preferences& p) const {
        return (reason==2 || reason==72) && !rendererTried && otherRenderer(p)==0 && !p.game.count("compat015.active");
    }
    slot_info quick{},rescue{};
    int quickMode=-1,rescueMode=-1,restoreMode=-1;
    bool emergency=false,alsoQuick=false,rescueLoad=false,autoLoad=false;
    TitleCache cache;
    void show(Page p,int selected=0) {
        page=p;row=selected;notice=0;armed=false;cache.pending.clear();
        while(hidden(row))row++; // the last row is always there
    }
    struct Override {string key,label,value,base;};
    vector<Override> changes;
    bool compare(const peel::Preferences& p,peel::Language lang) {
        using namespace peel;
        previous=false;changes.clear();recovered=p.game;
        auto prior=read(checkpoint(p)),now=effective(p);
        // Settings kept by a version before the choice existed were played on OpenGL.
        if(!prior.empty())prior.emplace(options[rendererRow].key,options[rendererRow].choices[0].value);
        if(!prior.empty()) {
            prior.emplace(options[DISPLAY_LOOKAHEAD].key,off.value);
            prior.emplace(options[DISPLAY_SCALING].key,"default");
            prior.emplace(options[DISPLAY_LATENCY].key,off.value);
            prior.emplace(options[DISPLAY_VK_DRIVER].key,"arm");
            prior.emplace(options[DISPLAY_SLIDER].key,off.value);
            prior.emplace(options[DISPLAY_TIMING].key,off.value);
#ifdef PEEL_IDLE_HEADER
            prior.emplace(options[DISPLAY_IDLE].key,options[DISPLAY_IDLE].choices[options[DISPLAY_IDLE].initial].value);
#endif
        }
        if(!prior.empty())prior.emplace(options[DISPLAY_VERT].key,off.value);
        if(!prior.empty())prior.emplace("peel_bottom_min",options[0].choices[lab::defaultBottomMinimum].value);
        if(!prior.empty())prior.emplace("peel_top_min",options[0].choices[lab::defaultTopMinimum].value);
        if(prior.size()!=now.size())return false;
        for(const auto& pair:now)if(!prior.count(pair.first))return false;
        auto add=[&](const string& key,string label,string from,string to,bool remove=false){
            if(now.at(key)==prior.at(key))return;
            changes.push_back({key,label,from,to});
            if(remove)recovered.erase(key);
            else recovered[key]=prior.at(key);
        };
        for(int i:fields) {
            auto& o=options[i];
            auto it=find_if(o.choices.begin(),o.choices.end(),[&](const auto& c){return c.value==prior.at(o.key);});
            if(it==o.choices.end())return false;
            add(o.key,o.name.get(lang),o.choices[p.index(i,true)].title.get(lang),it->title.get(lang));
        }
        auto mode=prior.at("peel_dynamic_scale");
        if(mode!="off" && mode!="bottom" && mode!="dual")return false;
        add("peel_dynamic_scale",Text{"Auto scale","자동 배율","动态分辨率","動態解析度"}.get(lang),
            lab::modeTitles[lab::scaleMode(p)].get(lang),lab::modeTitles[mode=="bottom"?1:mode=="dual"?2:0].get(lang),mode=="off");
        const int floor=lab::minimumIndex(prior.at("peel_top_min"),lab::defaultTopMinimum);
        if(options[0].choices[floor].value!=prior.at("peel_top_min"))return false;
        add("peel_top_min",lab::topMinimumLabel.get(lang),options[0].choices[lab::topMinimum(p)].title.get(lang),
            options[0].choices[floor].title.get(lang),floor==lab::defaultTopMinimum);
        const int bottom=lab::minimumIndex(prior.at("peel_bottom_min"),lab::defaultBottomMinimum);
        if(options[0].choices[bottom].value!=prior.at("peel_bottom_min"))return false;
        add("peel_bottom_min",lab::bottomMinimumLabel.get(lang),options[0].choices[lab::bottomMinimum(p)].title.get(lang),
            options[0].choices[bottom].title.get(lang),bottom==lab::defaultBottomMinimum);
        auto font=prior.at(GameFonts::key);
        if(!font.empty() && !peel_font::validName(font))return false;
        add(GameFonts::key,GameFonts::label.get(lang),GameFonts::title(p,lang),
            font.empty()?GameFonts::normal.get(lang):font,font.empty());
        auto pluginName=prior.at(plugin::key);
        // A recovery must never re-enable executable content without a fresh selection.
        if(pluginName!=".off" && pluginName!=plugin::selected(p))return false;
        add(plugin::key,"3GX",plugin::selected(p),pluginName,pluginName==".off");
        previous=!changes.empty();
        return previous;
    }
    // Recovery's fourth row saves a report with the helper. The first one covers the folder of the mods with a mount,
    // which an Android app may not do. Without a row the ones below it move up.
#ifdef PEEL_NO_MOUNTS
    static constexpr bool mounts=false;
#else
    static constexpr bool mounts=true;
#endif
    bool hidden(int i) const {return page==Recovery && (i==3?!LibraryTools::helper:!i && !mounts);}
    int line(int i) const {
        int n=i;
        for(int k=0;k<i;k++)n-=hidden(k);
        return n;
    }
    int count() const {return page==Overrides?int(changes.size()):page==Cache?3:page==Continue?2+int(alsoQuick):5;}
    enum ResumePolicy { Off, Ask, Automatic };
    static ResumePolicy policy(const peel::Preferences& p) {
        auto it=p.game.find("peel_quick_resume");
        if(it==p.game.end())return Off;
        return it->second=="auto"?Automatic:it->second=="on"?Ask:Off;
    }
    static bool enabled(const peel::Preferences& p) { return policy(p)!=Off; }
    static const char* policyName(const peel::Preferences& p,peel::Language lang) {
        static const peel::Text names[]={
            {"Off","끄기","关","關"},
            {"Ask first","확인 후 이어하기","先询问","先詢問"},
            {"Automatic","자동 이어하기","自动继续","自動繼續"}};
        return names[policy(p)].get(lang);
    }
    static bool write(peel::Preferences& p,peel::Values next) {
        if(!peel::unchanged(p.path,p.game) || !peel::save(p.path,next))return false;
        p.game=std::move(next);return true;
    }
    static bool toggle(peel::Preferences& p) {
        auto next=p.game;
        if(policy(p)==Automatic)next.erase("peel_quick_resume");
        else next["peel_quick_resume"]=enabled(p)?"auto":"on";
        return write(p,std::move(next));
    }
    static int currentMode(const peel::Preferences& p) {
        return peel::lab::scaleReady(p)?peel::lab::scaleMode(p):0;
    }
    // Prefer the most recent checkpoint. On a timestamp tie start with the
    // configured mode. Never silently switch files after showing the picker.
    static int latest(slot_info& out,const slot_set& slots,const peel::Preferences& p,bool emergency) {
        int best=-1;
        out={};
        const int first=currentMode(p);
        auto scan=emergency?slot_rescue_info:slot_quick_info;
        for(int i=0;i<3;++i) {
            int mode=(first+i)%3;
            slot_info file{};
            if(!scan(&file,&slots,mode) || !file.bytes)continue;
            if(best<0 || file.when>out.when || (file.when==out.when && file.ns>out.ns)) {
                out=file;
                best=mode;
            }
        }
        return best;
    }
    bool unchangedState(const slot_set& slots,bool recover) const {
        const auto& selected=recover?rescue:quick;
        int mode=recover?rescueMode:quickMode;
        auto scan=recover?slot_rescue_info:slot_quick_info;
        slot_info now{};
        if(mode<0 || !scan(&now,&slots,mode) || !now.bytes || strcmp(now.path,selected.path) ||
           now.bytes!=selected.bytes || now.when!=selected.when || now.ns!=selected.ns)return false;
        slot_picture pic{};
        return recover || !slot_picture_read(&now,&pic) || int(pic.mode)==mode;
    }
#ifdef PEEL_BACKGROUND_SAVE
    timespec gameSaved{};
    // Before the two below, for the same game.
    void checkSaves(const fs::path& file) {
        std::error_code ec;
        uint64_t title=0;
        banana::readProductCode(file,&title);
        if(((title>>32)&255)==14)title&=~0x0000000e00000000ULL; // an update's saves are the game's
        gameSaved=slot_game_saved(fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save",title);
    }
#endif
    bool findRescue(const slot_set& slots,const peel::Preferences& p) {
        rescueMode=latest(rescue,slots,p,true);
#ifdef PEEL_BACKGROUND_SAVE
        // The other modes are older still.
        if(rescueMode>=0 && !slot_current(&rescue,&gameSaved))rescueMode=-1;
#endif
        return rescueMode>=0;
    }
    bool offerResume(const slot_set& slots,const peel::Preferences& p) {
        load=rescueLoad=autoLoad=false;
        restoreMode=-1;
        emergency=findRescue(slots,p);
        bool hasQuick=enabled(p) && findQuick(slots,p);
        alsoQuick=emergency && hasQuick && compatible;
        if(!emergency && !hasQuick)return false;
        // Never choose between an emergency checkpoint and a regular save silently.
        if(!emergency && policy(p)==Automatic) {
            autoLoad=true;
            load=compatible && unchangedState(slots,false);
            if(load)restoreMode=quickMode;
            return false;
        }
        if(emergency)compatible=true;
#ifdef PEEL_BACKGROUND_SAVE
        // A session after the checkpoint may have left a newer state. Both are offered, the newer one first.
        const timespec last{quick.when,quick.ns};
        if(alsoQuick && slot_later(&last,rescue.when,rescue.ns)) {show(Continue,1);return true;}
#endif
        show(Continue,compatible?0:1);
        return true;
    }
    bool findQuick(const slot_set& slots,const peel::Preferences& p) {
        quickMode=latest(quick,slots,p,false);
        slot_picture pic{};
        compatible=quickMode>=0 && (!slot_picture_read(&quick,&pic) || int(pic.mode)==quickMode);
        return quickMode>=0;
    }
};
