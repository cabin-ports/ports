#include <libversion/version.h>

#include <cstdio>
#include <cstring>

static bool ok = true;

static void check(bool pass, const char *what) {
  if (!pass) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ok = false;
  }
}

int main() {
  check(std::strcmp(LIBVERSION_VERSION, "3.0.5") == 0, "version string");
  check(LIBVERSION_VERSION_ATLEAST(3, 0, 5), "atleast 3.0.5");
  check(!LIBVERSION_VERSION_ATLEAST(3, 0, 6), "not atleast 3.0.6");

  check(version_compare2("1.0", "1.0.0") == 0, "trailing zero component");
  check(version_compare2("0.0.2", "0.0.10") == -1, "numeric, not lexical");
  check(version_compare2("10.0.0", "9.9.9") == 1, "greater");
  check(version_compare2("999999999999999999", "1000000000000000000") == -1, "long numbers");
  check(version_compare2("1.0", "1.0a") == -1, "letter addendum");
  check(version_compare2("1.0alpha", "1.0beta") == -1, "alpha before beta");
  check(version_compare2("a", "A") == 0, "case ignored");

  check(version_compare4("1.0p1", "1.0p1", VERSIONFLAG_P_IS_PATCH, 0) == 1, "p as patch");
  check(version_compare4("1.0", "1.0", 0, VERSIONFLAG_LOWER_BOUND) == 1, "lower bound");
  check(version_compare4("1.0", "1.0", 0, VERSIONFLAG_UPPER_BOUND) == -1, "upper bound");
  return ok ? 0 : 1;
}
