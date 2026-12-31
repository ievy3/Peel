// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "settings.h"
#include "play-card/button-map.h"
#include "play-card/stick-calibration.h"
#include <algorithm>
#include <vector>
namespace peel {
inline constexpr const char* mapCodes[]={"b","y","select","start","up","down","left","right",
    "a","x","l","r","zl","zr","l3","r3","circle","dpad","off","right_swap","c_stick","c_stick_face"};
inline constexpr int mapChoices[]={8,0,9,1,10,11,12,13,3,2,4,5,6,7,MAP_OFF};
inline string mapKey(int i) {return string("peel_map_")+mapCodes[map_sources[i]];}
inline bool dualStick(int panelWidth=640) {
    static const int board=stick_board();
    if(board==STICK_DUAL)return true;
    if(board==STICK_SINGLE)return false;
    return panelWidth==640;
}
inline bool cameraRow(int i) {return i==MAP_L2_ROW || i==MAP_R2_ROW;}
inline int mapChoice(const Values& v,int i,int fallback) {
    auto it=v.find(mapKey(i));
    if(i>=MAP_L3_ROW && it!=v.end() && it->second==mapCodes[map_sources[i]])return map_sources[i];
    if(i==1 && it!=v.end() && it->second==mapCodes[MAP_CSTICK])return MAP_CSTICK;
    if(cameraRow(i) && it!=v.end() && it->second==mapCodes[MAP_CAMERA])return MAP_CAMERA;
    if(i==1 && it!=v.end() && it->second==mapCodes[MAP_RIGHT])
        return dualStick()?MAP_RIGHT:fallback;
    if(it!=v.end())for(int j=0;j<(i<2?3:15);++j){
        int n=i<2?MAP_STICK+j:mapChoices[j];
        if(it->second==mapCodes[n])return n;
    }
    return fallback;
}
inline button_map resolveMap(const Values& global,const Values& game={}) {
    button_map m{};
    for(int i=0;i<MAP_ROWS;++i)
        m.target[i]=mapChoice(game,i,mapChoice(global,i,map_sources[i]));
    if(m.target[1]==MAP_RIGHT && m.target[0]==MAP_DPAD)m.target[0]=MAP_STICK;
    return m;
}
struct ButtonEditor {
    enum {Swap=MAP_ROWS,Copy,Reset};
    enum Page {Grid,Choices,Sources,Confirm};
    bool open=false,local=false,failed=false,noCopies=false;
    int row=0,cursor=0;
    int tilt=0; // 0 off, 1 R2, 2 L2, 3 L3, 4 R3
    int tiltRow() const {return tilt==4?MAP_R3_ROW:tilt==3?MAP_L3_ROW:tilt==2?MAP_L2_ROW:tilt?MAP_R2_ROW:-1;}
    uint16_t live=0;
    int sx=0,sy=0,rx=0,ry=0,rightMode=2;
    Page page=Grid;
    string name;
    button_map base{},draft{};
    bool custom[MAP_ROWS]{};
    struct Source {string label;button_map config;uint16_t overrides;};
    vector<Source> sources;
    void start(const Preferences& p,const string& title) {
        *this=ButtonEditor{};
        local=p.local;
        name=local?title:"";
        base=local?resolveMap(p.global):resolveMap({});
        auto& layer=local?p.game:p.global;
        for(int i=0;i<MAP_ROWS;i++){
            int n=mapChoice(layer,i,-1);
            custom[i]=n>=0;
            draft.target[i]=custom[i]?n:base.target[i];
        }
        if(draft.target[1]==MAP_RIGHT && draft.target[0]==MAP_DPAD)draft.target[0]=MAP_STICK;
        tilt=p.index(graphicsRow-1,local);
        rightMode=p.index(stickRow,local);
        open=true;
    }
    void assign(int i,int value) {
        custom[i]=value>=0 && (local || value!=base.target[i]);
        draft.target[i]=value<0?base.target[i]:value;
    }
    int sharedWith(int i,int target) const {
        if(target==MAP_OFF || target==MAP_CAMERA || i==tiltRow())return -1;
        for(int j=0;j<MAP_ROWS;++j)
            if(j!=i && j!=tiltRow() && draft.target[j]==target)return j;
        return -1;
    }
    bool duplicate(int i) const {return sharedWith(i,draft.target[i])>=0;}
    void list(const Preferences& p) {
        sources.clear();
        error_code ec;
        Values names;
        try {names=read(namesPath);}catch(...){}
        fs::directory_iterator it(p.defaults.parent_path()/"games",ec),end;
        for(;it!=end && !ec;it.increment(ec)){
            auto path=it->path();
            if(path.extension()!=".conf" || path==p.path || !fs::is_regular_file(it->symlink_status(ec)))continue;
            try {
                auto v=read(path);
                uint16_t overrides=0;
                for(int i=0;i<MAP_ROWS;i++)if(mapChoice(v,i,-1)>=0)overrides|=1u<<i;
                if(!overrides)continue;
                string id=path.stem().string();
                string title=displayName(names,id);
                if(title.empty())title=v["peel_map_title"];
                if(title.empty())title=id;
                sources.push_back({title+"  ·  "+id.substr(0,5),resolveMap(p.global,v),overrides});
            }catch(...){continue;}
        }
        sort(sources.begin(),sources.end(),[](auto& a,auto& b){return a.label<b.label;});
        noCopies=sources.empty();
        if(!noCopies){page=Sources;cursor=0;}
    }
    bool apply(Preferences& p) {
        try {
            auto& layer=local?p.game:p.global;
            auto& path=local?p.path:p.defaults;
            if(path.empty() || read(path)!=layer)return false;
            auto next=layer;
            bool any=false;
            for(int i=0;i<MAP_ROWS;i++){
                if(i==1 && !dualStick() && !custom[i] && layer.count(mapKey(i)) && layer.at(mapKey(i))==mapCodes[MAP_RIGHT]) {
                    any=true;continue; // Keep a layout imported from a two-stick device.
                }
                if(custom[i]){next[mapKey(i)]=mapCodes[draft.target[i]];any=true;}
                else next.erase(mapKey(i));
            }
            if(local) {
                string clean=name;
                for(char& c:clean)if(c=='\r'||c=='\n')c=' ';
                if(!any)next.erase("peel_map_title");
                else if(!clean.empty())next["peel_map_title"]=clean;
            }
            if(next!=layer && !save(path,next))return false;
            layer.swap(next);
            open=false;return true;
        }catch(...){return false;}
    }
    bool rightEnabled() const {return options[stickRow].choices[rightMode].value!="off";}
    int activeTarget(int i) const {
        int target=draft.target[i];
        return target==MAP_RIGHT && !rightEnabled() ? MAP_DPAD : target;
    }
    int count() const {
        if(page==Sources)return int(sources.size());
        if(row==1)return dualStick() && rightEnabled()?5:4;
        return row==0?3:15+cameraRow(row)+(row>=MAP_L3_ROW);
    }
    int pages() const {return page==Choices || page==Sources?(count()+5)/6:1;}
    int option(int j) const {
        if(row==1) {
            // Keep Off last with or without the optional right-stick swap.
            if(j==2)return MAP_CSTICK;
            if(j==count()-1)return MAP_OFF;
        }
        if(row>=MAP_L3_ROW) {
            if(!j)return map_sources[row];
            if(j==1)return MAP_OFF;
            return mapChoices[j-2];
        }
        if(cameraRow(row)){if(!j)return MAP_CAMERA;--j;}
        return row<2?MAP_STICK+j:mapChoices[j];
    }
    void activate(const Preferences& p) {
        if(row==Swap){
            bool swap=draft.target[0]!=MAP_DPAD || draft.target[1]!=MAP_STICK;
            assign(0,swap?MAP_DPAD:MAP_STICK);assign(1,swap?MAP_STICK:MAP_DPAD);
        }else if(row==Copy) list(p);
        else if(row==Reset)page=Confirm;
        else {
            page=Choices;cursor=0;
            while(cursor+1<count() && option(cursor)!=activeTarget(row))++cursor;
        }
    }
    // Keys are physical libretro bits. A touch targets one control and never
    // also activates the focused control underneath a dialog.
    int event(Preferences& p,uint16_t down,int x=-1,int y=-1) {
        if(!open || (!down && x<0))return 0;
        noCopies=failed=false;
        bool back=down&1,ok=down&256,reset=down&512,saveNow=down&8;
        int v=(down&32?1:0)-(down&16?1:0),h=(down&128?1:0)-(down&64?1:0);
        if(x>=0){
            if(x<20 || x>=620)return 0;
            if(y>=422 && y<468) {
                back=x<184;
                if(page==Grid){reset=x>=194 && x<410; saveNow=x>=420;}
#ifdef PEEL_TOP_SIZE // a page has six of them, and there may be no D-pad
                else if(pages()>1 && x>=194 && x<410){cursor=(cursor/6+1)%pages()*6;return 1;}
#endif
                else ok=x>=420;
            }else if(page==Grid){
                if(y>=68 && y<344 && (y-68)%39<35 && (y-68)/39<7 && (x<314||x>=326)){
                    row=(y-68)/39+(x>=326?7:0);ok=true;
                }else if(y>=354 && y<400){row=Swap+(x-20)/203;ok=true;}
            }else if(page!=Confirm && y>=72 && y<396 && (y-72)%54<48){
                int j=cursor/6*6+(y-72)/54;
                if(j<count()){cursor=j;ok=true;}
            }
        }
        if(back){if(page==Grid)open=false;else page=Grid;return 2;}
        if(page==Confirm){
            if(ok){for(int i=0;i<MAP_ROWS;i++)assign(i,-1);page=Grid;}
        }else if(page!=Grid){
            int n=count();
            if(v)cursor=(cursor+v+n)%n;
            if(h)cursor=clamp(cursor+6*h,0,n-1);
            if(ok){
                if(page==Sources){
                    // Copy game overrides without pinning inherited rows to today's defaults.
                    const auto& src=sources[cursor];
                    for(int i=0;i<MAP_ROWS;i++)
                        assign(i,(!local || (src.overrides&(1u<<i)))?src.config.target[i]:-1);
                }else {
                    int choice=option(cursor);
                    if(row==1 && choice==MAP_RIGHT && draft.target[0]==MAP_DPAD)assign(0,MAP_STICK);
                    if(row==0 && choice==MAP_DPAD && draft.target[1]==MAP_RIGHT)assign(1,MAP_STICK);
                    assign(row,choice);
                }
                page=Grid;
            }
        }else if(saveNow){
            if(apply(p))return 3;
            failed=true;
        }else if(reset && row<MAP_ROWS)assign(row,-1);
        else if(ok)activate(p);
        else if(h)row=row<Swap?(row+7)%MAP_ROWS:Swap+(row-Swap+h+3)%3;
        else if(v){
            if(row>=Swap)row=(row==Reset?7:0)+(v>0?0:6);
            else if(row%7==(v>0?6:0))row=row<7?Swap:Reset;
            else row+=v;
        }
        return 1;
    }
    void draw(map_painter paint,Language lang) const;
};
} // namespace peel
