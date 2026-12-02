// Exercises the LRU cache, the three hash wrappers against published
// values, and a Bloom filter built on them.
#include <boxes/cache.hpp>
#include <boxes/boxes.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

using namespace boxes::hash;

static bool fail(const char* what) {
    std::fprintf(stderr, "libboxes test failed: %s\n", what);
    return false;
}

template <class H>
static uint64_t digest(H h, const std::string& s) {
    h.reset();
    h(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    return h.final();
}

// SMHasher's verification value: hashes of {0}, {0,1}, ... with seed
// 256 - length, rehashed, first four little-endian bytes.
template <class H>
static uint32_t smhasher_verification() {
    uint8_t key[256], hashes[8 * 256];
    for (int i = 0; i < 256; ++i) {
        key[i] = static_cast<uint8_t>(i);
        H h(256 - i);
        h.reset();
        h(key, i);
        const uint64_t v = h.final();
        std::memcpy(hashes + i * 8, &v, 8);
    }
    H h(0);
    h.reset();
    h(hashes, sizeof hashes);
    const uint64_t v = h.final();
    uint32_t out;
    std::memcpy(&out, &v, 4);
    return out;
}

static bool lru_evicts_least_recently_used() {
    auto cache = boxes::cache::makeLRU<int, std::string>(2);
    cache.insert(1, std::string("one"));
    cache.insert(2, std::string("two"));
    if (cache.at(1) != "one") return fail("lru at");  // 1 is now most recent
    cache.insert(3, std::string("three"));            // evicts 2
    return (cache.size() == 2 || fail("lru size")) &&
           (cache.contains(1) || fail("lru kept 1")) &&
           (!cache.contains(2) || fail("lru evicted 2")) &&
           (cache.at(3) == "three" || fail("lru 3"));
}

static bool hashes_match_published_values() {
    const std::string fox = "The quick brown fox jumps over the lazy dog";
    return (digest(XXHash64(0), "") == 0xef46db3751d8e999ULL || fail("xxh64 empty")) &&
           (digest(XXHash64(0), "abc") == 0x44bc2cf5ad770999ULL || fail("xxh64 abc")) &&
           (digest(XXHash64(0), "abc") != digest(XXHash64(42), "abc") || fail("xxh64 seed")) &&
           (digest(XXHash64(42), "abc") == 0x13c1d910702770e6ULL || fail("xxh64 seed 42")) &&
           (smhasher_verification<XXHash64>() == 0x024B7CF4u || fail("xxh64 verification")) &&
           (digest(Murmur2A_X64_64(0), "") == 0 || fail("murmur empty")) &&
           (digest(Murmur2A_X64_64(0), "a") == 0x071717d2d36b6b11ULL || fail("murmur a")) &&
           (digest(Murmur2A_X64_64(0), fox) == 0x5589ca33042a861bULL || fail("murmur fox")) &&
           (smhasher_verification<Murmur2A_X64_64>() == 0x1F0D3804u || fail("murmur verification")) &&
           (digest(BJOneAtATime(0), "a") == 0xca2e9442u || fail("oaat a")) &&
           (digest(BJOneAtATime(0), fox) == 0x519e91f5u || fail("oaat fox"));
}

static bool bloom_filter_remembers_members() {
    auto filter = boxes::filter::bloom::makeWithKirschMitzenmacherFamily<std::string>(
        1000, 0.001, XXHash64(1), Murmur2A_X64_64(2));
    if (filter.k() != 10 || filter.capacity() != 14400) return fail("bloom sizing");
    for (int i = 0; i < 100; ++i) filter.insert("member-" + std::to_string(i));
    for (int i = 0; i < 100; ++i) {
        if (!filter.contains("member-" + std::to_string(i))) return fail("bloom false negative");
    }
    int hits = 0;
    for (int i = 0; i < 100; ++i) hits += filter.contains("other-" + std::to_string(i));
    if (hits != 0) return fail("bloom absent keys");
    filter.clear();
    return filter.count() == 0 || fail("bloom clear");
}

int main() {
    const bool ok = lru_evicts_least_recently_used() && hashes_match_published_values() &&
                    bloom_filter_remembers_members();
    return ok ? 0 : 1;
}
