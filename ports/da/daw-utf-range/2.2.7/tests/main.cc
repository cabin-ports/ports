#include <daw/utf8.h>
#include <daw/utf_range/daw_utf_range.h>
#include <daw/utf_range/daw_utf_string.h>

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL %s\n", what);
    ++failures;
  }
}

int main() {
  // "h<e acute>llo": five code points in six bytes.
  daw::utf_string const s = "h\xC3\xA9llo";
  check(s.size() == 5 && s.raw_size() == 6, "utf_string size and raw_size");
  check(s.to_u32string() == U"héllo", "utf_string to_u32string");

  // U+20AC, three bytes.
  auto const euro =
      daw::range::create_char_range(daw::string_view("\xE2\x82\xAC"));
  check(euro.size() == 1 && euro.raw_size() == 3, "euro range size");
  check(*euro.begin() == 0x20AC, "euro code point");

  check(daw::utf_string("b") > daw::utf_string("a"), "utf_string ordering");
  check(daw::utf_string("\xC3\xA9") > daw::utf_string("z"),
        "ordering by code point");
  check(daw::utf_string("abd") > daw::utf_string("abc"), "ordering at last character");
  check(daw::utf_string("abcd") > daw::utf_string("abc"), "ordering by length");
  check(daw::utf_string("abc") < daw::utf_string("abcd"), "ordering, reversed");

  std::string const invalid = "\xC3\x28";
  std::string const valid = "\xC3\xA9";
  check(!daw::utf8::is_valid(invalid.begin(), invalid.end()), "invalid sequence");
  check(daw::utf8::is_valid(valid.begin(), valid.end()), "valid sequence");

  std::string out;
  daw::utf8::append(0x1F600, std::back_inserter(out));
  check(out == "\xF0\x9F\x98\x80", "append U+1F600 as F0 9F 98 80");

  std::string const bad = "a\xFF"
                          "b";
  std::string fixed;
  daw::utf8::replace_invalid(bad.begin(), bad.end(), std::back_inserter(fixed));
  check(fixed == "a\xEF\xBF\xBD"
                 "b",
        "replace_invalid inserts U+FFFD");
  std::string marked;
  daw::utf8::replace_invalid(bad.begin(), bad.end(), std::back_inserter(marked),
                             '?');
  check(marked == "a?b", "replace_invalid with a chosen marker");

  std::u16string u16;
  std::string const smile = "\xF0\x9F\x98\x80";
  daw::utf8::utf8to16(smile.begin(), smile.end(), std::back_inserter(u16));
  check(u16 == u"\xD83D\xDE00", "utf8to16 surrogate pair");

  if (failures != 0) {
    return 1;
  }
  std::printf("daw-utf-range 2.2.7 C++ ok\n");
  return 0;
}
