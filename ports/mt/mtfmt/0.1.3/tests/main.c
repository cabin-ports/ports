#include <stdio.h>
#include <string.h>

#include "mtfmt.h"

static byte_t heap[8192];

#define CHECK(cond)                                               \
  do {                                                            \
    if (!(cond)) {                                                \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,      \
              __LINE__, #cond);                                   \
      return 1;                                                   \
    }                                                             \
  } while (0)

/* Upstream reads every variadic argument with va_arg(.., iptr_t), so each one
   is passed as an iptr_t. */
#define A(x) ((iptr_t)(x))

/* Formats into a fresh string and compares with the expected text. */
#define FORMAT_EQ(expected, ...)                                  \
  do {                                                            \
    MString s;                                                    \
    CHECK(MSTR_SUCC(mstr_create_empty(&s)));                      \
    CHECK(MSTR_SUCC(mstr_format(&s, __VA_ARGS__)));               \
    CHECK(strcmp(mstr_c_str(&s), (expected)) == 0);               \
    mstr_free(&s);                                                \
  } while (0)

int main(void) {
  static const int32_t array[6] = {1, 1, 4, 5, 1, 4};
  MStrTime tm;
  MString s;
  MStringMatchResult found;
  usize_t free_before;
  uint32_t cfg;

  mstr_heap_init(heap, sizeof heap);
  free_before = mstr_heap_get_free_size();

  /* The library and this header agree on the compiler and on UTF-8. */
  cfg = mstr_configure();
  CHECK(MSTR_CONFIGURE_CC_VAL(cfg) == MSTR_BUILD_CC);
  CHECK((MSTR_CONFIGURE_CFG_VAL(cfg) & MSTRCFG_USE_UTF_8) != 0);

  FORMAT_EQ("@123-456-123@", "@{0:i32}-{1:i32}-{0:i32}@", 2, A(123), A(456));
  FORMAT_EQ("@10100101@245@165@a5@A5@",
            "@{0:i32:b}@{0:i32:o}@{0:i32:d}@{0:i32:h}@{0:i32:H}@", 1, A(0xa5));
  FORMAT_EQ("@+123@-123@ 0@", "@{0:i32:+}@{1:i32:+}@{2:i32: }@", 3, A(123), A(-123),
            A(0));
  FORMAT_EQ("@123     @     123@##123###@",
            "@{0:i32:<8}@{0:i32:>8}@{0:i32:#=8}@", 1, A(123));
  FORMAT_EQ("@255@65535@-1@", "@{0:u8}@{1:u16}@{2:i8}@", 3, A((uint8_t)0xff),
            A((uint16_t)0xffff), A((int8_t)0xff));
  FORMAT_EQ("@{1234}@", "@{{{0:i32}}}@", 1, A(1234));
  FORMAT_EQ("@1, 1, 4, 5, 1, 4@", "@{[0:i32]}@", 2, A(array), A(6));
  FORMAT_EQ("@0x1#0x1#0x4#0x5#0x1#0x4@", "@{[0:i32|:#:x]}@", 2, A(array),
            A(6));
  FORMAT_EQ("@0.000244140625@-0.25@", "@{0:q12}@{1:q2}@", 2, A(1), A(-1));

  memset(&tm, 0, sizeof tm);
  tm.year = 0x2023;
  tm.month = 0x05;
  tm.day = 0x06;
  tm.hour = 0x16;
  tm.minute = 0x55;
  tm.second = 0x19;
  tm.week = 0x6;
  tm.sub_second = 0x1234;
  FORMAT_EQ("@2023-05-06 16:55:19.1234@", "@{0:t:%g}@", 1, A(&tm));

  /* Errors are reported, not formatted around. */
  CHECK(MSTR_SUCC(mstr_create_empty(&s)));
  CHECK(mstr_format(&s, "@{0:i32}-{1:i32}@", 1, A(123)) ==
        MStr_Err_InvaildArgumentID);
  mstr_clear(&s);
  CHECK(mstr_format(&s, "@{0:i32}-{0:u32}@", 1, A(123)) ==
        MStr_Err_InvaildArgumentType);
  mstr_free(&s);

  /* Strings: the length counts code points, not bytes; the text outgrows the
     in-object buffer and is released back to the heap. */
  CHECK(MSTR_SUCC(mstr_create(&s, "h\xc3\xa9llo, \xe4\xb8\x96\xe7\x95\x8c, "
                                  "\xf0\x9f\x8d\xa5 and more")));
  CHECK(s.length == 21 && s.count == 29);
  CHECK(mstr_find(&s, &found, 0, "\xe7\x95\x8c", 3) == MStr_Ok);
  CHECK(found.is_matched && found.begin_pos == 8 && found.begin_offset == 11);
  CHECK(mstr_find(&s, &found, 0, "xyz", 3) == MStr_Ok && !found.is_matched);
  CHECK(MSTR_SUCC(mstr_retain(&s, MStringReplaceOption_All, "o", 1)));
  CHECK(s.length == 19);
  CHECK(strncmp(mstr_c_str(&s), "h\xc3\xa9ll, ", 7) == 0);
  CHECK(mstr_heap_get_free_size() < free_before);
  mstr_free(&s);
  CHECK(mstr_heap_get_free_size() == free_before);

  return 0;
}
