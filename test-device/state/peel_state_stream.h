// Peel 3DS experimental r24u state format. Local, trusted states only.
// 128 KiB independent Zstd frames. The bulk of FCRAM never enters a string/vector.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <istream>
#include <memory>
#include <ostream>
#include <streambuf>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <xxhash.h>
#include <zstd.h>

namespace PeelState {
enum Result { Ok, Missing, Invalid, Busy, WriteFailed, RestoreFailed, Unsupported };
constexpr size_t Block = 128 * 1024;
constexpr uint64_t Limit = 512ULL * 1024 * 1024;
constexpr uint64_t Version = 0x50534C5200240001ULL; // bump for incompatible core changes
struct Header {
    uint64_t version, game, length, digest;
};
static_assert(sizeof(Header) == 32);

struct File {
    int fd = -1;
    explicit File(int f) : fd(f) {}
    File(const File&) = delete;
    ~File() { if (fd >= 0) close(fd); }
    bool read_all(void* data, size_t size) {
        char* p = static_cast<char*>(data);
        while (size) {
            ssize_t n = read(fd, p, size);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return false;
            size -= n;
            p += n;
        }
        return true;
    }
    bool write_all(const void* data, size_t size) {
        auto p = static_cast<const char*>(data);
        while (size) {
            ssize_t n = write(fd, p, size);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return false;
            size -= n;
            p += n;
        }
        return true;
    }
};

// Keep homebrew with identical title IDs separate. Also detect replacement of a
// ROM at the same path without hashing gigabytes on each pause.
inline bool identify(const char* path, uint64_t& id) {
    File rom(open(path, O_RDONLY | O_CLOEXEC));
    struct stat st{};
    if (rom.fd < 0 || fstat(rom.fd, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0) return false;
    id = XXH64(path, strlen(path), st.st_size);
    std::array<char, 16384> sample;
    const auto size = std::min<size_t>(st.st_size, sample.size());
    for (off_t pos : {off_t(0), (st.st_size - off_t(size)) / 2, st.st_size - off_t(size)}) {
        if (lseek(rom.fd, pos, SEEK_SET) < 0 || !rom.read_all(sample.data(), size)) return false;
        id = XXH64(sample.data(), size, id);
    }
    return true;
}

struct Blocks {
    std::array<char, Block> plain;
    std::array<char, ZSTD_COMPRESSBOUND(Block)> packed;
};

class Writer final : public std::streambuf {
    File& file;
    std::unique_ptr<Blocks> blocks{new Blocks};
    std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)> ctx{ZSTD_createCCtx(), ZSTD_freeCCtx};
    Header h;
    bool failed = false;
    void put_block() {
        const size_t count = pptr() - pbase();
        setp(blocks->plain.data(), blocks->plain.data() + Block);
        if (!count || failed) return;
        if (count > Limit - h.length) { failed = true; return; }
        const size_t n = ZSTD_compressCCtx(ctx.get(), blocks->packed.data(), blocks->packed.size(),
                                          blocks->plain.data(), count, 1);
        if (ZSTD_isError(n)) { failed = true; return; }
        const uint32_t stored = n;
        failed = !file.write_all(&stored, sizeof stored) || !file.write_all(blocks->packed.data(), n);
        h.digest = XXH64(blocks->plain.data(), count, h.digest);
        h.length += count;
    }
    int_type overflow(int_type c) override {
        put_block();
        // Finish the core's save traversal even on ENOSPC, so it exits SAVING normally.
        if (!traits_type::eq_int_type(c, traits_type::eof())) sputc(traits_type::to_char_type(c));
        return traits_type::not_eof(c);
    }
public:
    Writer(File& f, uint64_t id) : file(f), h{Version, id, 0, id ^ Version} {
        setp(blocks->plain.data(), blocks->plain.data() + Block);
    }
    bool begin() { return ctx && file.write_all(&h, sizeof h); }
    bool finish() {
        put_block();
        return !failed && h.length && lseek(file.fd, 0, SEEK_SET) == 0 && file.write_all(&h, sizeof h);
    }
};

class Reader final : public std::streambuf {
    File& file;
    std::unique_ptr<Blocks> blocks{new Blocks};
    std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> ctx{ZSTD_createDCtx(), ZSTD_freeDCtx};
    Header h{};
    uint64_t remaining = 0, digest = 0;
    int_type underflow() override {
        if (!remaining) return traits_type::eof();
        uint32_t size;
        if (!file.read_all(&size, sizeof size) || size == 0 || size > blocks->packed.size() ||
            !file.read_all(blocks->packed.data(), size)) return traits_type::eof();
        const size_t wanted = std::min<uint64_t>(remaining, Block);
        char* data = blocks->plain.data();
        if (ZSTD_decompressDCtx(ctx.get(), data, wanted, blocks->packed.data(), size) != wanted)
            return traits_type::eof();
        remaining -= wanted;
        digest = XXH64(data, wanted, digest);
        setg(data, data, data + wanted);
        return traits_type::to_int_type(*data);
    }
public:
    explicit Reader(File& f) : file(f) {}
    bool complete() const { return !remaining && gptr() == egptr() && h.digest == digest; }
    bool restart() {
        remaining = h.length;
        digest = h.game ^ Version;
        setg(nullptr, nullptr, nullptr);
        return lseek(file.fd, sizeof h, SEEK_SET) == sizeof h;
    }
    bool verify(uint64_t id) {
        if (!ctx || !file.read_all(&h, sizeof h) || h.version != Version || h.game != id ||
            !h.length || h.length > Limit || !restart()) return false;
        while (remaining) {
            if (underflow() == traits_type::eof()) return false;
            gbump(int(egptr() - gptr()));
        }
        char extra;
        return complete() && read(file.fd, &extra, 1) == 0 && restart();
    }
};

struct Pending {
    std::string path;
    ~Pending() { if (!path.empty()) unlink(path.c_str()); }
};

template<class Save, class Load>
Result transfer(const char* dir, const char* rom, bool load, Save save, Load restore) {
    uint64_t id;
    if (!identify(rom, id)) return Unsupported;
    char basename[48];
    snprintf(basename, sizeof basename, "/%016llx.ps1", (unsigned long long)id);
    const std::string path = std::string(dir) + basename;
    if (load) {
        File input(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
        if (input.fd < 0) return errno == ENOENT ? Missing : Invalid;
        struct stat st{};
        if (fstat(input.fd, &st) || !S_ISREG(st.st_mode)) return Invalid;
        Reader reader(input);
        if (!reader.verify(id)) return Invalid;
        std::istream stream(&reader);
        // The archive can destroy the running system before decoding all fields.
        // Once restoration starts, any error must return to the launcher.
        try {
            restore(stream);
            return stream.good() && reader.complete() ? Ok : RestoreFailed;
        } catch (...) { return RestoreFailed; }
    }
    if (mkdir(dir, 0755) && errno != EEXIST) return WriteFailed;
    Pending tmp{path + ".tmp.XXXXXX"};
    File output(mkstemp(tmp.path.data()));
    if (output.fd < 0) { tmp.path.clear(); return WriteFailed; }
    {
        Writer writer(output, id);
        if (!writer.begin()) return WriteFailed;
        std::ostream stream(&writer);
        save(stream);
        if (!stream.good() || !writer.finish()) return WriteFailed;
    }
    if (fsync(output.fd)) return WriteFailed;
    const int rc = close(output.fd);
    output.fd = -1;
    if (rc || rename(tmp.path.c_str(), path.c_str())) return WriteFailed;
    tmp.path.clear();
    File parent(open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (parent.fd >= 0) fsync(parent.fd);
    return Ok;
}
} // namespace PeelState
