#include <libhat.hpp>

#include <array>
#include <cstddef>
#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::fprintf(stderr, "libhat: %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                   \
        }                                                                 \
    } while (0)

int main() {
    // 256 bytes so the SIMD kernels run, not only the scalar tail.
    alignas(16) std::array<std::byte, 256> buf{};
    const unsigned char code[] = {0x48, 0x8D, 0x05, 0x11, 0x22, 0x33, 0x44, 0xE8};
    for (std::size_t i = 0; i < sizeof code; ++i) {
        buf[200 + i] = static_cast<std::byte>(code[i]);
    }

    constexpr auto compiled = hat::compile_signature<"48 8D 05 ? ? ? ? E8">();
    const auto hit = hat::find_pattern(buf.begin(), buf.end(), compiled);
    CHECK(hit.has_result());
    CHECK(hit.get() == buf.data() + 200);

    const auto parsed = hat::parse_signature("48 8D ? 11 ? 33 44 E8");
    CHECK(parsed.has_value());
    const auto hit2 = hat::find_pattern(buf.begin(), buf.end(), parsed.value());
    CHECK(hit2.has_result());
    CHECK(hit2.get() == buf.data() + 200);

    // A literal byte that differs must not match, whatever the wildcards say.
    const auto miss = hat::parse_signature("48 8D ? 11 ? 33 44 E9");
    CHECK(miss.has_value());
    CHECK(!hat::find_pattern(buf.begin(), buf.end(), miss.value()).has_result());

    // Nibble wildcard: 0x3? matches 0x33 only through its high nibble.
    const auto nibble = hat::parse_signature("11 22 3? 44");
    CHECK(nibble.has_value());
    CHECK(hat::find_pattern(buf.begin(), buf.end(), nibble.value()).get() == buf.data() + 203);

    // Only the 16-byte-aligned hit counts under X16: offset 200 is not aligned.
    CHECK(!hat::find_pattern(buf.begin(), buf.end(), compiled, hat::scan_alignment::X16).has_result());
    buf[64] = std::byte{0x48};
    buf[65] = std::byte{0x8D};
    buf[66] = std::byte{0x05};
    buf[71] = std::byte{0xE8};
    CHECK(hat::find_pattern(buf.begin(), buf.end(), compiled, hat::scan_alignment::X16).get() == buf.data() + 64);
    CHECK(hat::find_pattern(buf.begin(), buf.end(), compiled).get() == buf.data() + 64);

    CHECK(!hat::parse_signature("").has_value());
    CHECK(hat::parse_signature("").error() == hat::signature_error::empty_signature);
    CHECK(hat::parse_signature("? ?").error() == hat::signature_error::missing_masked_byte);

    return failures == 0 ? 0 : 1;
}
