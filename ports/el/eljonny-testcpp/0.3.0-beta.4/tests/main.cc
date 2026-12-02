#include <TestCPP/TestCPP.h>

#include <cstdio>
#include <stdexcept>
#include <string>

using TestCPP::Assertions;
using TestCPP::TestCase;
using TestCPP::TestFailedException;
using TestCPP::TestSuite;

static int failures = 0;

static void check(bool pass, const char* what) {
  if (!pass) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

static bool fails(void (*fn)(), std::string* what = nullptr) {
  try {
    fn();
  } catch (const TestFailedException& e) {
    if (what) *what = e.what();
    return true;
  }
  return false;
}

int main() {
  TestCase ok("ok", [] {
    Assertions::assertEquals(4, 2 + 2);
    Assertions::assertNotEquals(std::string("a"), std::string("b"));
  }, false);
  check(ok.go(), "passing case");

  TestCase bad("bad", [] { Assertions::assertEquals(1, 2); }, false);
  check(!bad.go(), "failing case");

  TestSuite suite("suite",
                  TestCase("p", [] { Assertions::assertTrue(3 > 2); }, false),
                  TestCase("f", [] { Assertions::assertFalse(true); }, false));
  suite.run();
  check(suite.getLastRunSuccessCount() == 1, "suite success count");
  check(suite.getLastRunFailCount() == 1, "suite failure count");

  std::string what;
  check(fails([] { Assertions::assertTrue(false, "msg"); }, &what),
        "assertTrue(false) throws");
  check(what == "Boolean Truth assertion failed!\nmsg\n", "assertTrue what()");

  check(!fails([] {
          Assertions::assertThrows([] { throw std::runtime_error("x"); });
        }),
        "assertThrows accepts a throw");
  check(fails([] { Assertions::assertThrows([] {}); }),
        "assertThrows rejects no throw");
  check(!fails([] { Assertions::assertNoThrows([] {}); }),
        "assertNoThrows accepts no throw");
  check(fails([] { Assertions::assertNoThrows([] { throw 1; }); }),
        "assertNoThrows rejects a throw");

  return failures == 0 ? 0 : 1;
}
