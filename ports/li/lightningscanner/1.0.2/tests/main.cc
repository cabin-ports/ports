// Parses IDA-style patterns and scans a buffer for them with each ScanMode,
// checking the exact match addresses, the first of two matches, near-miss
// decoys, the scan bound and the not-found result.
#include <LightningScanner/CpuInfo.hpp>
#include <LightningScanner/LightningScanner.hpp>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace LightningScanner;

namespace {

int failures = 0;

void check(bool ok, const char* what, const char* mode) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s (%s)\n", what, mode);
        ++failures;
    }
}

// The SIMD backends load a whole register at every offset below the scan
// size, so the scanned size stays well inside the buffer.
constexpr std::size_t kBufSize = 4096;
constexpr std::size_t kScanSize = kBufSize - 128;

constexpr std::size_t kSmallDecoyAt = 600;
constexpr std::size_t kSmallAt = 1000;
constexpr std::size_t kSmallAgainAt = 3000;
constexpr std::size_t kLargeDecoyAt = 1500;
constexpr std::size_t kLargeAt = 2051;
constexpr std::size_t kPastBoundAt = kScanSize + 4;

std::uint8_t buf[kBufSize];

constexpr std::uint8_t kSmall[] = {0x48, 0x8b, 0x05, 0x11, 0x22,
                                   0x33, 0x44, 0x48, 0x89};
constexpr std::uint8_t kPastBound[] = {0xc0, 0xff, 0xee, 0x77, 0x15};

void fill() {
    std::memcpy(buf + kSmallAt, kSmall, sizeof kSmall);
    // A later copy: Find returns the first.
    std::memcpy(buf + kSmallAgainAt, kSmall, sizeof kSmall);
    // Matches all but the last byte.
    std::memcpy(buf + kSmallDecoyAt, kSmall, sizeof kSmall - 1);
    for (std::size_t i = 0; i < 40; ++i) {
        buf[kLargeAt + i] = static_cast<std::uint8_t>(i * 0x11 + 0x10);
    }
    // The first 32 bytes of the large pattern, then a mismatch.
    std::memcpy(buf + kLargeDecoyAt, buf + kLargeAt, 32);
    buf[kLargeDecoyAt + 32] = 0x99;
    std::memcpy(buf + kPastBoundAt, kPastBound, sizeof kPastBound);
}

std::uint8_t* addr(ScanResult result) { return result.Get<std::uint8_t>(); }

template <ScanMode Mode>
void scan(const char* mode) {
    const Scanner<Mode> small("48 8b 05 ?? ?? ?? ?? 48 89");
    ScanResult found = small.Find(buf, kScanSize);
    check(found.Get<std::uint8_t>() == buf + kSmallAt,
          "small pattern found at its offset", mode);
    check(found.Get<std::uint8_t>(3) == buf + kSmallAt + 3,
          "ScanResult::Get adds the offset", mode);

    // 40 bytes, past one AVX2 and two SSE4.2 registers.
    const Scanner<Mode> large(
        "10 21 32 43 54 ?? 76 87 98 A9 BA CB DC ED FE 0F 20 31 42 53 "
        "? 75 86 97 a8 b9 ca db ec fd 0e 1f 30 ?? 52 63 74 85 96 a7");
    check(addr(large.Find(buf, kScanSize)) == buf + kLargeAt,
          "large pattern found at its offset", mode);

    const Scanner<Mode> absent("de ad ?? ef");
    check(addr(absent.Find(buf, kScanSize)) == nullptr,
          "absent pattern yields nullptr", mode);

    const Scanner<Mode> pastBound("c0 ff ee ?? 15");
    check(addr(pastBound.Find(buf, kScanSize)) == nullptr,
          "match past the scan size is not found", mode);
    check(addr(pastBound.Find(buf, kScanSize + 8)) == buf + kPastBoundAt,
          "match inside a larger scan size is found", mode);
}

} // namespace

int main() {
    fill();

    const Pattern p("48 8B ?? 05 ? 7f");
    const std::uint8_t data[] = {0x48, 0x8b, 0x00, 0x05, 0x00, 0x7f};
    const std::uint8_t mask[] = {0xff, 0xff, 0x00, 0xff, 0x00, 0xff};
    check(p.unpaddedSize == 6, "unpaddedSize counts pattern bytes", "Pattern");
    check(p.data.size() == Pattern::Alignment &&
              p.mask.size() == Pattern::Alignment,
          "data and mask padded to Alignment", "Pattern");
    check(reinterpret_cast<std::uintptr_t>(p.data.data()) %
                  Pattern::Alignment ==
              0,
          "data aligned to Alignment", "Pattern");
    bool bytes = true;
    for (std::size_t i = 0; i < Pattern::Alignment; ++i) {
        bytes = bytes && p.data[i] == (i < 6 ? data[i] : 0) &&
                p.mask[i] == (i < 6 ? mask[i] : 0);
    }
    check(bytes, "data and mask bytes", "Pattern");
    const Pattern large("00 11 22 33 44 55 66 77 88 99 aa bb cc dd ee ff "
                        "00 11 22 33 44 55 66 77 88 99 aa bb cc dd ee ff 01");
    check(large.unpaddedSize == 33 && large.data.size() == 64,
          "33 bytes padded to 64", "Pattern");

    const CpuInfo& cpu = CpuInfo::GetCpuInfo();
    std::printf("sse4.2 %d avx2 %d\n", cpu.sse42Supported ? 1 : 0,
                cpu.avx2Supported ? 1 : 0);

    // A mode the CPU lacks falls back to the best one it has.
    scan<ScanMode::Scalar>("Scalar");
    scan<ScanMode::Sse42>("Sse42");
    scan<ScanMode::Avx2>("Avx2");

    if (failures != 0) {
        return 1;
    }
    std::puts("lightningscanner: ok");
    return 0;
}
