#include <cstdio>

#include <graphemebreak.h>
#include <linebreak.h>
#include <unibreakbase.h>
#include <unibreakdef.h>
#include <wordbreak.h>

static int failures;

static void check(const char *what, const char *got, const char *want, size_t n)
{
  size_t i;
  for (i = 0; i < n; ++i) {
    if (got[i] != want[i]) {
      std::printf("%s: brks[%u] = %d, want %d\n", what, (unsigned)i, got[i], want[i]);
      ++failures;
      return;
    }
  }
}

int main(void)
{
  /* Rows of the Unicode 17.0.0 test files that the package ships. */
  static const utf32_t lb_spaces[] = {0x61, 0x20, 0x20, 0x62};
  static const utf32_t lb_crlf[] = {0x0D, 0x0A};
  static const utf32_t wb_spaces[] = {0x61, 0x20, 0x20, 0x62};
  static const utf32_t gb_mark[] = {0x61, 0x0308};
  static const utf32_t gb_flags[] = {0x61, 0x1F1E6, 0x1F1E7, 0x200D, 0x1F1E8, 0x62};
  static const utf8_t hello[] = {'H', 'e', 'l', 'l', 'o', ' ', 'w', 'o', 'r', 'l', 'd'};
  /* e, U+0301 (CC 81), x */
  static const utf8_t e_acute[] = {0x65, 0xCC, 0x81, 0x78};
  char brks[16];

  if (unibreak_version != UNIBREAK_VERSION || UNIBREAK_VERSION != 0x0800) {
    std::printf("unibreak_version = %#x\n", unibreak_version);
    ++failures;
  }

  {
    /* U+0301 in UTF-8, read by the installed unibreakdef.h API */
    static const utf8_t acute[] = {0xCC, 0x81};
    size_t pos = 0;
    if (ub_get_next_char_utf8(acute, 2, &pos) != 0x301 || pos != 2) {
      std::puts("ub_get_next_char_utf8");
      ++failures;
    }
  }

  init_linebreak();
  init_wordbreak();
  init_graphemebreak();

  /* LineBreakTest.txt: × 0061 × 0020 × 0020 ÷ 0062 ÷ */
  set_linebreaks_utf32(lb_spaces, 4, "en", brks);
  {
    const char want[] = {LINEBREAK_NOBREAK, LINEBREAK_NOBREAK, LINEBREAK_ALLOWBREAK,
                         LINEBREAK_INDETERMINATE};
    check("line spaces", brks, want, 4);
  }
  /* LineBreakTest.txt: × 000D × 000A ÷ */
  set_linebreaks_utf32(lb_crlf, 2, "en", brks);
  {
    const char want[] = {LINEBREAK_NOBREAK, LINEBREAK_MUSTBREAK};
    check("line crlf", brks, want, 2);
  }
  set_linebreaks_utf8(hello, 11, "en", brks);
  {
    const char want[] = {2, 2, 2, 2, 2, LINEBREAK_ALLOWBREAK, 2, 2, 2, 2,
                         LINEBREAK_INDETERMINATE};
    check("line hello", brks, want, 11);
  }
  if (is_line_breakable(' ', 'w', "en") != LINEBREAK_ALLOWBREAK ||
      is_line_breakable('a', 'b', "en") != LINEBREAK_NOBREAK) {
    std::puts("is_line_breakable");
    ++failures;
  }

  /* WordBreakTest.txt: ÷ 0061 ÷ 0020 × 0020 ÷ 0062 ÷ */
  set_wordbreaks_utf32(wb_spaces, 4, "en", brks);
  {
    const char want[] = {WORDBREAK_BREAK, WORDBREAK_NOBREAK, WORDBREAK_BREAK,
                         WORDBREAK_BREAK};
    check("word spaces", brks, want, 4);
  }

  /* GraphemeBreakTest.txt: ÷ 0061 × 0308 ÷ */
  set_graphemebreaks_utf32(gb_mark, 2, "en", brks);
  {
    const char want[] = {GRAPHEMEBREAK_NOBREAK, GRAPHEMEBREAK_BREAK};
    check("grapheme mark", brks, want, 2);
  }
  /* GraphemeBreakTest.txt: ÷ 0061 ÷ 1F1E6 × 1F1E7 × 200D ÷ 1F1E8 ÷ 0062 ÷ */
  set_graphemebreaks_utf32(gb_flags, 6, "en", brks);
  {
    const char want[] = {GRAPHEMEBREAK_BREAK,   GRAPHEMEBREAK_NOBREAK, GRAPHEMEBREAK_NOBREAK,
                         GRAPHEMEBREAK_BREAK,   GRAPHEMEBREAK_BREAK,   GRAPHEMEBREAK_BREAK};
    check("grapheme flags", brks, want, 6);
  }
  set_graphemebreaks_utf8(e_acute, 4, "en", brks);
  {
    const char want[] = {GRAPHEMEBREAK_NOBREAK, GRAPHEMEBREAK_INSIDEACHAR, GRAPHEMEBREAK_BREAK,
                         GRAPHEMEBREAK_BREAK};
    check("grapheme utf8", brks, want, 4);
  }

  return failures != 0;
}
