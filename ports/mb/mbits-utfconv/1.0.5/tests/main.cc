#include <utf/utf.hpp>
#include <utf/version.hpp>

#include <cstdio>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

static_assert(UTFCONV_VERSION_MAJOR == 1 && UTFCONV_VERSION_MINOR == 0 &&
                  UTFCONV_VERSION_PATCH == 5,
              "version.hpp numbers");

}  // namespace

int main() {
  check(std::string(UTFCONV_NAME) == "utfconv" &&
            std::string(UTFCONV_VERSION_STABILITY).empty(),
        "version.hpp strings");
  check(utf::version.to_string() == "1.0.5", "utf::version");
  check(utf::get_version() == utf::version,
        "the library's get_version() matches the header");

  // U+00E9 (2 UTF-8 bytes) and U+1F600 (4 UTF-8 bytes, a UTF-16 pair).
  const std::string u8 = "h\xC3\xA9\xF0\x9F\x98\x80";
  const std::u16string u16 = {u'h', 0x00E9, 0xD83D, 0xDE00};
  const std::u32string u32 = {U'h', 0x00E9, 0x1F600};

  check(utf::as_u16(u8) == u16, "UTF-8 to UTF-16");
  check(utf::as_u32(u8) == u32, "UTF-8 to UTF-32");
  check(utf::as_str8(u16) == u8, "UTF-16 to UTF-8");
  check(utf::as_u32(u16) == u32, "UTF-16 to UTF-32");
  check(utf::as_u16(u32) == u16, "UTF-32 to UTF-16");
  check(utf::as_str8(u32) == u8, "UTF-32 to UTF-8");

  check(utf::is_valid(u8) && utf::is_valid(u16) && utf::is_valid(u32),
        "valid strings");
  check(!utf::is_valid(std::string_view("\xC3", 1)), "truncated UTF-8");
  check(!utf::is_valid(std::u16string{0xD83D}), "lone high surrogate");
  check(!utf::is_valid(std::string_view("\xC0\x80", 2)), "overlong UTF-8");

#ifdef __cpp_lib_char8_t
  const std::u8string v8 = u8"hé\U0001F600";
  check(utf::as_u8(u16) == v8 && utf::as_u8(u32) == v8 && utf::as_u8(u8) == v8,
        "to UTF-8 char8_t");
  check(utf::as_u16(v8) == u16 && utf::as_u32(v8) == u32 &&
            utf::as_str8(v8) == u8 && utf::is_valid(v8),
        "from UTF-8 char8_t");
#endif

  return failures;
}
