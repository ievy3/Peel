// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace peel::plugin {
inline constexpr auto key="peel_3gx";
inline std::string selected(const Preferences& p) {
    auto it=p.game.find(key);
    return it==p.game.end()?".off":it->second;
}
inline fs::path directory(const Preferences& p) {
    const auto& id=p.shared.titleId;
    if(id.size()!=16 || id.find_first_not_of("0123456789ABCDEF")!=string::npos)return {};
    return fs::path(p.shared.root).parent_path().parent_path().parent_path().parent_path()
           /"sdmc/luma/plugins"/id;
}
inline bool safe(const fs::path& dir,const std::string& name) {
    if(dir.empty() || !graphics::SafeName(name) || name.back()==' ' ||
       strcasecmp(fs::path(name).extension().c_str(),".3gx"))return false;
    const auto file=dir/name;
    std::error_code ec;
    return file.is_absolute() && file.string().size()<=255 &&
           graphics::Regular(file) && fs::canonical(file,ec)==file && !ec;
}
inline std::vector<std::string> scan(const fs::path& dir) {
    std::vector<std::string> names{".off"};
    std::error_code ec;
    if(!dir.empty() && fs::canonical(dir,ec)==dir && !ec)
        for(fs::directory_iterator it(dir,ec),end;!ec && it!=end;it.increment(ec)){
            auto n=it->path().filename().string();
            if(safe(dir,n))names.push_back(n);
        }
    std::sort(names.begin()+1,names.end());
    return names;
}
inline void prepare(const Preferences& p,bool bypass) {
    unsetenv("PEEL_3GX");unsetenv("PEEL_PLUGIN_PATH");unsetenv("PEEL_PLUGIN_MISSING");
    const auto name=selected(p);
    if(bypass || name==".off")return;
    auto dir=directory(p);
    if(safe(dir,name))setenv("PEEL_PLUGIN_PATH",(dir/name).c_str(),1);
    else setenv("PEEL_PLUGIN_MISSING","1",1);
}
}
