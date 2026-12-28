// g++ -O2 -std=c++20 -I<core>/externals/xxHash test-stream.cpp -lzstd -o test-stream
#define XXH_INLINE_ALL
#include "peel_state_stream.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <vector>

using namespace PeelState;
namespace fs = std::filesystem;
static long peak() {
    rusage r{};
    assert(!getrusage(RUSAGE_SELF, &r));
    return r.ru_maxrss;
}

static std::string contents(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
// What one thread wrote before compression moved to workers.
static std::string reference(uint64_t id, const std::string& plain) {
    Header h{Version, id, plain.size(), id ^ Version};
    std::string out(reinterpret_cast<char*>(&h), sizeof h);
    std::vector<char> packed(ZSTD_COMPRESSBOUND(Block));
    for (size_t at = 0; at < plain.size(); at += Block) {
        const size_t count = std::min(Block, plain.size() - at);
        const uint32_t n = ZSTD_compress(packed.data(), packed.size(), plain.data() + at, count, 1);
        out.append(reinterpret_cast<const char*>(&n), sizeof n).append(packed.data(), n);
        h.digest = XXH64(plain.data() + at, count, h.digest);
    }
    return out.replace(0, sizeof h, reinterpret_cast<char*>(&h), sizeof h);
}
static void test_background(const fs::path& root) {
    const fs::path dir = root / "background", rom = root / "background.3dsx";
    std::ofstream(rom) << "background";
    uint64_t id;
    std::string path;
    assert(locate(dir.c_str(), rom.c_str(), id, path));
    std::string plain;
    for (unsigned i = 0; plain.size() < 40 * Block + 777; ++i) plain += std::to_string(i * 2654435761u);
    auto write = [&](std::ostream& out) {
        // Uneven pieces across block borders, as an archive writes them.
        for (size_t at = 0, n = 1; at < plain.size(); at += n, n = n * 7 % 300007 + 1)
            out.write(plain.data() + at, std::min(n, plain.size() - at));
    };
    Committer committer;
    assert(committer.finish(false) == Committer::Idle && committer.finish(true) == Committer::Idle);
    auto start = [&] {
        auto pending = std::make_unique<Pending>();
        assert(stage(dir.c_str(), rom.c_str(), write, *pending) == Ok);
        return pending;
    };
    auto pending = start();
    assert(!fs::exists(path) && fs::exists(pending->temporary));
    committer.start(std::move(pending));
    assert(committer.finish(true) == Ok && committer.finish(false) == Committer::Idle);
    const std::string first = contents(path);
    assert(first == reference(id, plain));
    // The previous state survives until the commit, and an abandoned stage leaves nothing.
    plain += "newer";
    pending = start();
    assert(contents(path) == first);
    pending.reset();
    assert(contents(path) == first && std::distance(fs::directory_iterator(dir), fs::directory_iterator{}) == 1);
    committer.start(start());
    int rc;
    while ((rc = committer.finish(false)) == Committer::Running) usleep(1000);
    assert(rc == Ok && contents(path) == reference(id, plain));
    // A failed rename is reported and leaves no temporary file.
    fs::remove(path);
    fs::create_directory(path);
    committer.start(start());
    assert(committer.finish(true) == WriteFailed);
    assert(std::distance(fs::directory_iterator(dir), fs::directory_iterator{}) == 1);
    fs::remove_all(dir);
    fs::remove(rom);
    puts("PASS worker output matches one thread, background commit, previous state kept until rename");
}

int main() {
    char tmp[] = "/tmp/peel-state-XXXXXX";
    assert(mkdtemp(tmp));
    const fs::path root(tmp), rom = root / "game.3dsx";
    std::ofstream(rom) << "test";
    std::array<char, Block> data{}, buf{};
    for (size_t i = 0; i < Block; ++i) data[i] = char((i >> 3) ^ i);
    bool called = false;
    auto save = [&](std::ostream& out) {
        for (unsigned i = 0; i < 2048; ++i) {
            data[0] = char(i);
            out.write(data.data(), Block);
        }
        out << "end";
    };
    auto restore = [&](std::istream& in) {
        called = true;
        for (unsigned i = 0; i < 2048; ++i) {
            data[0] = char(i);
            in.read(buf.data(), Block);
            assert(in && buf == data);
        }
        in.read(buf.data(), 3);
        assert(in && !memcmp(buf.data(), "end", 3));
    };
    auto run = [&](bool load) { return transfer(tmp, rom.c_str(), load, save, restore); };
    test_background(root);
    assert(run(true) == Missing);
    long start = peak();
    assert(run(false) == Ok);
    fs::path slot;
    for (const auto& entry : fs::directory_iterator(root))
        if (entry.path().extension() == ".ps1") slot = entry.path();
    assert(fs::file_size(slot) > 100);
    // Short writes after the placeholder header must preserve the last good slot.
    rlimit old{};
    assert(!getrlimit(RLIMIT_FSIZE, &old));
    signal(SIGXFSZ, SIG_IGN);
    rlimit tiny{100, old.rlim_max};
    assert(!setrlimit(RLIMIT_FSIZE, &tiny));
    assert(run(false) == WriteFailed);
    assert(!setrlimit(RLIMIT_FSIZE, &old));
    assert(run(true) == Ok && called);
    // Simulate shutdown during serialization, bypassing the temporary file's destructor.
    const auto original = fs::file_size(slot);
    const auto child = fork();
    assert(child >= 0);
    if (!child) {
        transfer(tmp, rom.c_str(), false, [&](std::ostream& out) {
            data.fill('x');
            // More blocks than the workers hold, so some have reached the file.
            for (int i = 0; i < 8; ++i) out.write(data.data(), Block);
            _exit(out.good() ? 42 : 1);
        }, restore);
        _exit(2);
    }
    int status = 0;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 42);
    called = false;
    assert(fs::file_size(slot) == original && run(true) == Ok && called);
    fs::path partial;
    for (const auto& entry : fs::directory_iterator(root))
        if (entry.path().string().starts_with(slot.string() + ".tmp.")) partial = entry.path();
    assert(!partial.empty() && fs::file_size(partial) > sizeof(Header));
    fs::remove(partial);
    puts("PASS interrupted overwrite leaves the previous state readable");
    printf("256 MiB + tail roundtrip, peak RSS increase %ld KiB\n", peak() - start);
    assert(peak() - start < 8192);
    assert(transfer(tmp, rom.c_str(), true, save, [](std::istream&){ throw 1; }) == RestoreFailed);
    called = false;
    std::ofstream(rom) << "TEST";
    assert(run(true) == Missing);
    std::ofstream(rom) << "test";
    auto n = fs::file_size(slot);
    std::ofstream(slot, std::ios::app) << 'x';
    assert(run(true) == Invalid);
    fs::resize_file(slot, n);
    for (auto offset : {0, 8, 16, 24, 32, 55}) {
        std::fstream f(slot, std::ios::in | std::ios::out | std::ios::binary);
        f.seekg(offset);
        char v = f.get();
        f.seekp(offset);
        f.put(v ^ 0x40).flush();
        assert(run(true) == Invalid);
        f.seekp(offset);
        f.put(v);
    }
    fs::resize_file(slot, n - 1);
    assert(run(true) == Invalid && !called);
    assert(std::distance(fs::directory_iterator(root), fs::directory_iterator{}) == 2);
    fs::remove_all(root);
    puts("PASS roundtrip, failed overwrite, missing, ROM change, corruption, trailing data, truncation, restore exception");
}
