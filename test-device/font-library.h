// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "include/peel_paths.h"
#include "r29/shared-font.h"

namespace peel {
struct GameFonts {
    static constexpr const char* key="peel_shared_font";
    static constexpr Text label{"Shared font","공유 글꼴","共享字库","共用字型"};
    static constexpr Text normal{"Default","기본값","默认","預設"};
    static constexpr Text retry{"Invalid font. Selection unchanged.","잘못된 글꼴입니다. 기존 선택을 유지합니다.",
                                "字库无效，已保留原设置。","字型無效，已保留原設定。"};
    static constexpr Text missing{"File missing. Using default.","파일이 없어 기본 글꼴을 사용합니다.",
                                  "找不到文件，使用默认字库。","找不到檔案，使用預設字型。"};
    static constexpr Text cold{"Next launch · Start without a save state","다음 실행 시 적용 · 저장 상태 없이 시작하세요",
                               "下次启动时生效，请勿读取即时存档。","下次啟動時生效，請勿載入即時存檔。"};
    vector<string> files;
    fs::path root;
    string rejected;
    static string selected(const Preferences& prefs) {
        auto it=prefs.game.find(key);
        return it==prefs.game.end()?string{}:it->second;
    }
    static string title(const Preferences& prefs,Language lang) {
        auto s=selected(prefs);
        if(s.empty())return normal.get(lang);
        if(!peel_font::validName(s))return missing.get(lang);
        return s==peel_font::legacy?"sysdata/"+s:s.substr(peel_font::folder.size());
    }
    bool found(const Preferences& prefs) const {
        auto s=selected(prefs);
        return s.empty() || find(files.begin(),files.end(),s)!=files.end();
    }
    void scan() {
        files.clear();
        rejected.clear();
        error_code ec;
        root=fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?PEEL_LEGACY_ROOT "/save":PEEL_DATA_ROOT "/save";
        root/="Azahar/sysdata";
        if(fs::is_regular_file(fs::symlink_status(root/"shared_font.bin",ec)))
            files.emplace_back(peel_font::legacy);
        auto dir=root/"fonts";
        if(!fs::is_directory(fs::symlink_status(dir,ec)))return;
        for(fs::directory_iterator it(dir,ec),end; !ec && it!=end;it.increment(ec)){
            string name="fonts/"+it->path().filename().string();
            if(peel_font::validName(name) && fs::is_regular_file(it->symlink_status(ec)))
                files.push_back(name);
        }
        sort(files.begin(),files.end());
    }
    void change(Preferences& p,int step) {
        if(!p.local || p.path.empty())return;
        auto current=rejected.empty()?selected(p):rejected;
        scan();
        p.failed=false;
        auto pos=find(files.begin(),files.end(),current);
        int count=int(files.size())+1;
        int index=pos==files.end()?0:int(pos-files.begin())+1;
        int target=step?(index+count+step)%count:0;
        auto next=p.game;
        if(!target)next.erase(key);
        else next[key]=files[target-1];
        try {
            if(target){
                // Validate on selection only. Never retain the font in the picker.
                vector<uint8_t> scratch(peel_font::limit);
                if(!peel_font::load(root.string(),next[key],scratch.data(),scratch.size())){
                    rejected=next[key];
                    return;
                }
            }
            p.failed=next!=p.game && (read(p.path)!=p.game || !save(p.path,next));
            if(!p.failed)p.game.swap(next);
        }catch(...){p.failed=true;}
    }
};
} // namespace peel
