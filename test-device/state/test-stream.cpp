// g++ -O2 -std=c++20 -I<core>/externals/xxHash test-stream.cpp -lzstd -o test-stream
#define XXH_INLINE_ALL
#include "peel_state_stream.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <csignal>
#include <sys/resource.h>

using namespace PeelState;
namespace fs = std::filesystem;
static long peak() {
    rusage r{};
    assert(!getrusage(RUSAGE_SELF, &r));
    return r.ru_maxrss;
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
