// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by the library and the APT loader. Only the current game's profile
// can opt in. No file is copied into NAND or switched globally at launch.
#pragma once
#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <unistd.h>

namespace peel_font {
constexpr std::string_view legacy = "shared_font.bin";
constexpr std::string_view folder = "fonts/";
constexpr size_t prefix = 0x80;
constexpr size_t limit = 0x332000;

inline bool validName(std::string_view name) {
    if (name == legacy) return true;
    if (name.substr(0, folder.size()) != folder) return false;
    name.remove_prefix(folder.size());
    if (name.size() <= 4 || name.size() > 255 || name.front() == '.' ||
        name.substr(name.size()-4) != ".bin") return false;
    return std::none_of(name.begin(), name.end(), [](unsigned char c) {
        return c < 32 || c == 127 || c == '/' || c == '\\';
    });
}

// Check the same offsets that BCFNT::RelocateSharedFont will visit. A RAM
// dump can already be relocated, so infer the base from FINF, not a constant.
inline bool valid(const uint8_t* data, size_t bytes) {
    if (!data || bytes < prefix + 20 || bytes > limit) return false;
    auto half = [](const uint8_t* p) -> uint32_t { return p[0] | (p[1] << 8); };
    auto word = [&](const uint8_t* p) -> uint32_t { return half(p) | (half(p+2) << 16); };
    const auto* f = data + prefix;
    const uint32_t region = word(data+4), length = word(data+8);
    if (word(data) != 2 || region < 1 || region > 4 || length > bytes-prefix || length < 20 ||
        (std::memcmp(f,"CFNT",4) && std::memcmp(f,"CFNU",4)) ||
        half(f+4) != 0xfeff || half(f+6) != 20 || word(f+12) != length) return false;
    const uint32_t count = word(f+16);
    if (count < 4 || count > (length-20)/8) return false;
    uint32_t pos = 20, base = 0, next_map = 0, next_width = 0;
    bool widths = false, maps = false;
    for (uint32_t i=0; i<count; ++i) {
        if (length-pos < 8) return false;
        const auto* s = f + pos;
        const uint32_t size = word(s+4);
        if (size < 8 || size > length-pos) return false;
        if (i == 0) {
            if (std::memcmp(s,"FINF",4) || size < 32 || word(s+16) < pos+size+8) return false;
            base = word(s+16) - (pos+size+8);
            if (base > UINT32_MAX-length) return false;
            next_width = word(s+20);
            next_map = word(s+24);
        } else if (i == 1) {
            if (std::memcmp(s,"TGLP",4) || size < 32) return false;
            const uint32_t sheet = word(s+28) - base;
            const uint32_t sheets = half(s+16), stride = word(s+12);
            if (!sheets || !stride || sheet < pos+32 || sheet > pos+size ||
                stride > (pos+size-sheet)/sheets) return false;
        } else if (!std::memcmp(s,"CWDH",4)) {
            if (size < 16 || next_width != base+pos+8 || half(s+8) > half(s+10) ||
                half(s+10)-half(s+8)+1 > (size-16)/3) return false;
            widths = true;
            next_width = word(s+12);
        } else if (!std::memcmp(s,"CMAP",4)) {
            if (size < 22 || next_map != base+pos+8 || half(s+8) > half(s+10)) return false;
            const uint32_t method = half(s+12);
            if (method > 2 || (method == 1 && half(s+10)-half(s+8)+1 > (size-20)/2) ||
                (method == 2 && half(s+20) > (size-22)/4)) return false;
            maps = true;
            next_map = word(s+16);
        } else {
            return false;
        }
        pos += size;
    }
    return widths && maps && !next_map && !next_width && pos == length;
}

struct Fd {
    int fd;
    explicit Fd(int file) : fd(file) {}
    Fd(const Fd&) = delete;
    Fd& operator=(const Fd&) = delete;
    ~Fd() { if (fd >= 0) ::close(fd); }
};

inline bool load(const std::string& sysdata, const std::string& name,
                 uint8_t* destination, size_t capacity) {
    if (!validName(name) || !destination) return false;
    constexpr int dirs = O_RDONLY | O_CLOEXEC | O_DIRECTORY | O_NOFOLLOW;
    Fd root(::open(sysdata.c_str(), dirs));
    if (root.fd < 0) return false;
    const bool named = name != legacy;
    Fd fonts(named ? ::openat(root.fd, "fonts", dirs) : -1);
    Fd file(::openat(named ? fonts.fd : root.fd, name.c_str() + (named ? folder.size() : 0),
                     O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK));
    struct stat st{};
    if (file.fd < 0 || fstat(file.fd,&st) || !S_ISREG(st.st_mode) ||
        st.st_size < off_t(prefix+20) || uint64_t(st.st_size) > std::min(limit,capacity)) return false;
    const size_t bytes = size_t(st.st_size);
    // APT has not published this memory yet. Clear rejected data before fallback.
    size_t done = 0;
    while (done < bytes) {
        const auto n = ::read(file.fd, destination+done, bytes-done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += size_t(n);
    }
    uint8_t extra;
    if (done != bytes || ::read(file.fd,&extra,1) != 0 || !valid(destination,bytes)) {
        std::memset(destination,0,done);
        return false;
    }
    destination[prefix+3] = 'U';
    return true;
}
} // namespace peel_font
