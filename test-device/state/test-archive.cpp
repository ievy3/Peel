// SPDX-License-Identifier: GPL-3.0-or-later
// The page table arrays skip most of the archive's work when saving. The bytes must stay those
// of the plain archive, or states from earlier releases would not load. Built by
// tools/ci/run-source-checks.sh against the patched core headers.
#include <cassert>
#include <chrono>
#include <cstdio>
#include <sstream>
#include "common/archives.h"
#include "common/logging/log.h"
#include "core/memory.h"

SERIALIZE_EXPORT_IMPL(BufferMem)

namespace Common::Log {
void FmtLogMessageImpl(Class, Level, const char*, unsigned int, const char*, fmt::string_view,
                       const fmt::format_args&) {}
void Stop() {}
} // namespace Common::Log

// The same format as binary_oarchive under another type, which takes the element by element path.
class PlainArchive
    : public boost::archive::binary_oarchive_impl<PlainArchive, char, std::char_traits<char>> {
public:
    explicit PlainArchive(std::ostream& out) : binary_oarchive_impl(out, 0) {
        init(0u);
    }
};
#include <boost/archive/impl/archive_serializer_map.ipp>
#include <boost/archive/impl/basic_binary_oarchive.ipp>
#include <boost/archive/impl/basic_binary_oprimitive.ipp>
template class boost::archive::detail::archive_serializer_map<PlainArchive>;
template class boost::archive::basic_binary_oarchive<PlainArchive>;
template class boost::archive::binary_oarchive_impl<PlainArchive, char, std::char_traits<char>>;
BOOST_SERIALIZATION_REGISTER_ARCHIVE(PlainArchive)
BOOST_SERIALIZATION_USE_ARRAY_OPTIMIZATION(PlainArchive)

constexpr std::size_t N = Memory::PAGE_TABLE_NUM_ENTRIES;
struct Table {
    std::array<MemoryRef, N> refs;
    std::array<Memory::PageType, N> types{};
};

template <class Archive>
static std::string Save(Table& a, Table& b, double* seconds = nullptr) {
    std::ostringstream out;
    Archive ar(out);
    const auto start = std::chrono::steady_clock::now();
    // Two tables in one archive, so the second one meets classes and objects already described
    ar & a.refs;
    ar & a.types;
    ar & b.refs;
    ar & b.types;
    if (seconds) {
        *seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }
    return out.str();
}

static void Check(const char* name, Table& a, Table& b) {
    double before, after;
    const auto plain = Save<PlainArchive>(a, b, &before);
    const auto fast = Save<oarchive>(a, b, &after);
    assert(plain == fast);
    auto x = std::make_unique<Table>(), y = std::make_unique<Table>();
    std::istringstream in(fast);
    iarchive ar(in);
    ar & x->refs;
    ar & x->types;
    ar & y->refs;
    ar & y->types;
    assert(Save<oarchive>(*x, *y) == fast);
    for (std::size_t i = 0; i < N; ++i) {
        assert(!x->refs[i] == !a.refs[i] && x->types[i] == a.types[i]);
    }
    printf("PASS %s: %zu bytes unchanged, %.0f -> %.0f ms\n", name, fast.size(), before * 1e3, after * 1e3);
}

int main() {
    auto a = std::make_unique<Table>(), b = std::make_unique<Table>();
    Check("empty tables", *a, *b);
    const std::shared_ptr<BackingMem> one = std::make_shared<BufferMem>(1 << 16);
    const std::shared_ptr<BackingMem> two = std::make_shared<BufferMem>(1 << 16);
    for (std::size_t i = 0; i < 40000; ++i) {
        a->refs[0x100 + i] = MemoryRef(i & 1 ? one : two, i);
        a->types[0x100 + i] = Memory::PageType::Memory;
    }
    b->refs[0x14000] = MemoryRef(two, 16);
    b->types[0x14001] = Memory::PageType::RasterizerCachedMemoryWatchpoint;
    Check("mapped pages", *a, *b);
    // Edges, single holes and runs around the batch size
    for (std::size_t i : {std::size_t{0}, N - 1, std::size_t{511}, std::size_t{513}, std::size_t{1026}}) {
        b->refs[i] = MemoryRef(one, i & 0xfff);
        b->types[i] = Memory::PageType::RasterizerCachedMemory;
    }
    Check("borders", *b, *a);
}
