#include <cstdio>
#include <cstring>

#include "mtfmt.hpp"

static byte_t heap[8192];

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,        \
                   __LINE__, #cond);                                     \
      return 1;                                                          \
    }                                                                    \
  } while (0)

int main() {
  // Upstream reads every variadic argument with va_arg(.., iptr_t), so each is
  // passed as an iptr_t.
  mstr_heap_init(heap, sizeof heap);
  const usize_t free_before = mstr_heap_get_free_size();

  {
    mtfmt::string formatted =
        mtfmt::string::format_variable("{0:i32}|{1:i32:#>5}", iptr_t{123}, iptr_t{45})
            .or_value("error");
    CHECK(formatted == "123|###45");
    CHECK(formatted.length() == 9);

    // Too few arguments for the pattern: the error path yields the fallback.
    mtfmt::string failed =
        mtfmt::string::format_variable("{0:i32}-{1:i32}", iptr_t{1}).or_value("error");
    CHECK(failed == "error");

    // Code points are counted, not bytes.
    mtfmt::string utf8 = "\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80";
    CHECK(utf8.length() == 3);
    CHECK(utf8.byte_count() == 12);

    mtfmt::string example = "Example";
    CHECK(example.find("mp").or_value(-2) == 3);
    CHECK(example.find("s").or_value(-2) == -1);

    mtfmt::string retained = "Exa#mmp#ml#ee";
    CHECK(retained.retain("#m").is_succ());
    CHECK(retained == "Exampl#ee");
    CHECK(retained.byte_count() == 9);
  }

  CHECK(mstr_heap_get_free_size() == free_before);
  return 0;
}
