// SPDX-License-Identifier: GPL-3.0-or-later
// Profile validation, ordering and .active format from Peel r22.1 core/file_sys/peel_mods.h.
#pragma once
#include <algorithm>
#include <cerrno>
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <unistd.h>

namespace banana {
    uint64_t read3dsProgramId(const std::string& path);
    std::string readProductCode(const std::string& path, uint64_t* programId);
}

namespace peel::graphics {
namespace fs = std::filesystem;
inline bool SafeName(const std::string& name) {
    return !name.empty() && name.size() <= 96 && name.front() != '.' &&
           name.find_first_of("/\\") == std::string::npos &&
           std::none_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; });
}
inline bool Folder(const fs::path& path) {
    std::error_code ec;
    return fs::is_directory(fs::symlink_status(path, ec));
}
inline bool Regular(const fs::path& path) {
    std::error_code ec;
    return fs::is_regular_file(fs::symlink_status(path, ec));
}
inline bool Valid(const fs::path& path) {
    if (!Folder(path)) return false;
    int patches = 0;
    for (auto name : {"code.ips", "code.bps", "exefs/code.ips", "exefs/code.bps"}) {
        if (Regular(path / name)) ++patches;
    }
    return patches <= 1 && (patches || Folder(path / "romfs") || Folder(path / "romfs_ext"));
}
// Opt in per title. Missing or unavailable selections load no overrides.
// An explicit ".default" retains the legacy Azahar search order.
inline std::string Read(const std::string& root) {
    const auto dir = root + "peel/";
    std::error_code ec;
    if (!Folder(dir) || !fs::exists(dir + ".active", ec)) return ".off";
    std::ifstream in(dir + ".active");
    std::string name;
    if (std::getline(in, name) && (name == ".default" ||
        (SafeName(name) && Valid(dir + name)))) return name;
    return ".off";
}
inline bool Save(const std::string& root, const std::string& name) {
    const auto dir = root + "peel/";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec || !Folder(dir) || !(name == ".default" || name == ".off" ||
        (SafeName(name) && Valid(dir + name)))) return false;
    auto tmp = dir + ".active.XXXXXX";
    const int fd = mkstemp(tmp.data());
    if (fd < 0) return false;
    const auto line = name + "\n";
    bool ok = write(fd, line.data(), line.size()) == static_cast<ssize_t>(line.size()) &&
              fsync(fd) == 0;
    ok = close(fd) == 0 && ok;
    if (ok && std::rename(tmp.c_str(), (dir + ".active").c_str()) == 0) return true;
    std::remove(tmp.c_str());
    return false;
}
inline bool Profiles(const std::string& root, std::vector<std::string>& choices) {
    choices={".default", ".off"};
    if(root.empty())return false;
    const auto dir = root + "peel/";
    std::error_code ec;
    const auto status=fs::symlink_status(dir,ec);
    if(ec && ec!=std::errc::no_such_file_or_directory)return false;
    if(!fs::exists(status))return true;
    if(!fs::is_directory(status))return false;
    {
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            const auto name = it->path().filename().string();
            if (SafeName(name) && Valid(it->path())) choices.push_back(name);
        }
    }
    if(ec)return false;
    std::sort(choices.begin() + 2, choices.end());
    return true;
}
inline int Cycle(const std::string& root, int delta, char* out, size_t size) {
    std::vector<std::string> choices;
    if (!out || size < 97 || !Profiles(root,choices)) return -1;
    auto pos = std::find(choices.begin(), choices.end(), Read(root)) - choices.begin();
    if (size_t(pos) >= choices.size()) pos = 1;
    if (delta) {
        pos = (pos + choices.size() + (delta < 0 ? -1 : 1)) % choices.size();
        if (!Save(root, choices[pos])) return -1;
    }
    std::snprintf(out, size, "%s", choices[pos].c_str());
    return int(choices.size()) - 2;
}

struct Shared {
    fs::path saveDir;
    std::string root, titleId, profile;
    // Scan on entry and selection changes only, never from the render loop.
    bool profileHeader=false,legacyHeader=false;
    void checkHeaders() {
        legacyHeader=!root.empty() && Regular(fs::path(root)/"exheader.bin");
        profileHeader=!root.empty() && SafeName(profile) &&
            Regular(fs::path(root)/"peel"/profile/"exheader.bin");
    }
    // These are disk IDs, in the order displayed by the pause menu.
    static constexpr int scales[] = {0,5,1,2,3,4};
    static constexpr int halfScale=5, mods=6;
    std::array<int,mods> picks{1,1,0,1,0,0};
    // False when the file exists but could not be read. It is then left alone.
    bool readable=true;

    void load(const fs::path& dir, uint64_t id) {
        saveDir = dir;
        picks = {1,1,0,1,0,0};
        readable=true;
        errno=0;
        FILE* f = fopen((dir/"peel-gles.cfg").c_str(), "r");
        if (!f) readable=errno==ENOENT || errno==ENOTDIR;
        if (f) {
            // Older v1 files omit the optional half-scale flag.
            int a[mods];
            int n=fscanf(f,"v1 %1d %1d %1d %1d %1d %1d",a,a+1,a+2,a+3,a+4,a+5);
            if (n>=5)
                for (int i=0;i<n;++i) if (a[i]>=0 && a[i]<=(i==2 ? 5 : 1)) picks[i]=a[i];
            if (ferror(f)) readable=false;
            fclose(f);
        }
        root.clear();
        titleId.clear();
        profile.clear();
        profileHeader=legacyHeader=false;
        if (!id) return;
        if (((id>>32)&255)==14) id &= ~0x0000000e00000000ULL;
        char hex[17];
        snprintf(hex,sizeof hex,"%016llX",static_cast<unsigned long long>(id));
        titleId=hex;
        root=(dir/"Azahar/load/mods"/hex).string()+"/";
        profile=Read(root);
        checkHeaders();
    }
    int index(int i) const {
        if (i==mods) return 0;
        if (i!=2) return picks[i];
        return int(std::find(scales,scales+6,picks[2])-scales);
    }
    bool change(int i,int choice,int delta) {
        if (i==mods) {
            if (root.empty()) return true;
            char name[100]{};
            if (!delta) {
                if (!Save(root,".off")) return false;
                profile=".off";
            } else {
                if (Cycle(root,delta,name,sizeof name)<0) return false;
                profile=name;
            }
            checkHeaders();
            return true;
        }
        if (!readable) return false;
        std::error_code ec;
        fs::create_directories(saveDir,ec);
        if (ec) return false;
        auto tmp=(saveDir/"peel-gles.cfg.XXXXXX").string();
        int fd=mkstemp(tmp.data());
        if (fd<0) return false;
        auto a=picks;
        a[i]=i==2 ? scales[choice] : choice;
        bool ok=dprintf(fd,"v1 %d %d %d %d %d %d\n",a[0],a[1],a[2],a[3],a[4],a[5])>0;
        if (ok) ok=fsync(fd)==0;
        if (close(fd) || !ok || rename(tmp.c_str(),(saveDir/"peel-gles.cfg").c_str())) {
            unlink(tmp.c_str());
            return false;
        }
        picks=a;
        return true;
    }
};
} // namespace peel::graphics
