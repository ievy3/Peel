// Peel 3DS experimental r24u state format. Local, trusted states only.
// 128 KiB independent Zstd frames. The bulk of FCRAM never enters a string/vector.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <istream>
#include <memory>
#include <mutex>
#include <ostream>
#include <sched.h>
#include <streambuf>
#include <string>
#include <system_error>
#include <sys/stat.h>
#include <thread>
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

// Compression runs beside the traversal of the emulated system. The frames are
// independent, so the file is the same as with one thread. Two workers and four
// blocks keep the extra memory near 2 MiB.
class Writer final : public std::streambuf {
    static constexpr unsigned Slots = 4, Workers = 2;
    static constexpr uint64_t Early = 1 << 20;
    struct Slot : Blocks { size_t count = 0; };
    using Context = std::unique_ptr<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)>;
    File& file;
    std::unique_ptr<std::array<Slot, Slots>> slots{new std::array<Slot, Slots>};
    std::array<Context, Workers> ctx{Context{ZSTD_createCCtx(), ZSTD_freeCCtx},
                                     Context{ZSTD_createCCtx(), ZSTD_freeCCtx}};
    std::array<std::thread, Workers> workers;
    unsigned running = 0;
    std::mutex mutex;
    std::condition_variable changed;
    uint64_t produced = 0, taken = 0, written = 0; // blocks, guarded by the mutex
    bool stopping = false;
    std::atomic<bool> failed{false};
    uint64_t queued = 0; // bytes
    uint64_t stored_bytes = sizeof(Header), started = Early; // file offsets
    Header h;            // touched by whoever writes the block at `written`

    Slot& slot(uint64_t sequence) { return (*slots)[sequence % Slots]; }
    void next_block() {
        auto& plain = slot(produced).plain;
        setp(plain.data(), plain.data() + Block);
    }
    size_t compress(Slot& s, ZSTD_CCtx* context) {
        const size_t n = ZSTD_compressCCtx(context, s.packed.data(), s.packed.size(), s.plain.data(), s.count, 1);
        if (!ZSTD_isError(n)) return n;
        failed = true;
        return 0;
    }
    void store(Slot& s, size_t n) {
        if (failed) return;
        const uint32_t stored = n;
        if (!file.write_all(&stored, sizeof stored) || !file.write_all(s.packed.data(), n)) failed = true;
        stored_bytes += sizeof stored + n;
        start_writeback();
        h.digest = XXH64(s.plain.data(), s.count, h.digest);
        h.length += s.count;
    }
    // Let the storage work while the rest is compressed, so the final fsync has
    // little left. A full queue can still hold up this writer, nobody else. Commit still syncs
    // before it renames. The first MiB is left out, since finish() writes its header.
    void start_writeback() {
        const uint64_t end = stored_bytes & ~uint64_t{0xffff};
        if (end < started + Early) return;
        sync_file_range(file.fd, started, end - started, SYNC_FILE_RANGE_WRITE);
        started = end;
    }
    void work(ZSTD_CCtx* context) {
        // The emulation thread can be bound to one CPU.
        cpu_set_t all;
        memset(&all, 0xff, sizeof all);
        sched_setaffinity(0, sizeof all, &all);
        std::unique_lock lock(mutex);
        for (;;) {
            changed.wait(lock, [&] { return taken < produced || stopping; });
            if (taken == produced) return;
            const uint64_t sequence = taken++;
            lock.unlock();
            const size_t n = compress(slot(sequence), context);
            lock.lock();
            changed.wait(lock, [&] { return written == sequence; });
            lock.unlock();
            store(slot(sequence), n);
            lock.lock();
            ++written;
            changed.notify_all();
        }
    }
    void put_block() {
        const size_t count = pptr() - pbase();
        next_block();
        if (!count || failed) return;
        if (count > Limit - queued) { failed = true; return; }
        queued += count;
        slot(produced).count = count;
        if (!running) {
            Slot& s = slot(produced);
            store(s, compress(s, ctx[0].get()));
            return;
        }
        {
            std::unique_lock lock(mutex);
            ++produced;
            changed.notify_all();
            changed.wait(lock, [&] { return produced - written < Slots; });
        }
        next_block();
    }
    int_type overflow(int_type c) override {
        put_block();
        // Finish the core's save traversal even on ENOSPC, so it exits SAVING normally.
        if (!traits_type::eq_int_type(c, traits_type::eof())) sputc(traits_type::to_char_type(c));
        return traits_type::not_eof(c);
    }
    void stop() {
        {
            std::lock_guard lock(mutex);
            stopping = true;
        }
        changed.notify_all();
        for (; running; --running) workers[running - 1].join();
    }
public:
    Writer(File& f, uint64_t id) : file(f), h{Version, id, 0, id ^ Version} { next_block(); }
    ~Writer() { stop(); }
    bool begin() {
        for (auto& c : ctx) if (!c) return false;
        if (!file.write_all(&h, sizeof h)) return false;
        try {
            for (; running < Workers; ++running)
                workers[running] = std::thread([this, c = ctx[running].get()] { work(c); });
        } catch (const std::system_error&) {} // the caller compresses if none started
        return true;
    }
    bool finish() {
        put_block();
        stop();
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

// A complete temporary stream that has not reached storage yet. Until commit
// renames it, the previous state stays in place.
struct Pending {
    std::string dir, path, temporary;
    File file{-1};
    ~Pending() { if (!temporary.empty()) unlink(temporary.c_str()); }
    Result commit() {
        if (fsync(file.fd)) return WriteFailed;
        const int rc = close(file.fd);
        file.fd = -1;
        if (rc || rename(temporary.c_str(), path.c_str())) return WriteFailed;
        temporary.clear();
        File parent(open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
        if (parent.fd >= 0) fsync(parent.fd);
        return Ok;
    }
};

inline bool locate(const char* dir, const char* rom, uint64_t& id, std::string& path) {
    if (!identify(rom, id)) return false;
    char basename[48];
    snprintf(basename, sizeof basename, "/%016llx.ps1", (unsigned long long)id);
    path = std::string(dir) + basename;
    return true;
}

template<class Save>
Result stage(const char* dir, const char* rom, Save save, Pending& out) {
    uint64_t id;
    if (!locate(dir, rom, id, out.path)) return Unsupported;
    out.dir = dir;
    if (mkdir(dir, 0755) && errno != EEXIST) return WriteFailed;
    out.temporary = out.path + ".tmp.XXXXXX";
    out.file.fd = mkstemp(out.temporary.data());
    if (out.file.fd < 0) { out.temporary.clear(); return WriteFailed; }
    Writer writer(out.file, id);
    if (!writer.begin()) return WriteFailed;
    std::ostream stream(&writer);
    save(stream);
    return stream.good() && writer.finish() ? Ok : WriteFailed;
}

// Commits one staged state while the game runs on. Storage can take seconds.
class Committer {
public:
    enum { Idle = -1, Running = -2 };
    ~Committer() { join(); }
    void start(std::unique_ptr<Pending> pending) {
        join();
        result = Running;
        try {
            Pending* p = pending.get();
            worker = std::thread([this, p] {
                std::unique_ptr<Pending> owned(p);
                const int rc = owned->commit();
                owned.reset();
                result = rc;
            });
            pending.release();
        } catch (const std::system_error&) { result = pending->commit(); }
    }
    // Reports the result of a start once. Running is only returned without wait.
    int finish(bool wait) {
        if (!wait && result == Running) return Running;
        join();
        return result.exchange(Idle);
    }
    void join() { if (worker.joinable()) worker.join(); }
private:
    std::thread worker;
    std::atomic<int> result{Idle};
};

template<class Save, class Load>
Result transfer(const char* dir, const char* rom, bool load, Save save, Load restore) {
    if (load) {
        uint64_t id;
        std::string path;
        if (!locate(dir, rom, id, path)) return Unsupported;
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
    Pending pending;
    const Result rc = stage(dir, rom, save, pending);
    return rc == Ok ? pending.commit() : rc;
}
} // namespace PeelState
