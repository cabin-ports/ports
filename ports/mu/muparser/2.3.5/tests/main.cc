#include <cmath>
#include <cstdio>
#include <muParser.h>
#include <muParserInt.h>
#include <muParserTest.h>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond);             \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

int main() {
  mu::Parser p;
  double a = 2;
  p.DefineVar("a", &a);
  p.SetExpr("a*2+sin(0)");
  CHECK(p.Eval() == 4.0);
  a = 5;
  CHECK(p.Eval() == 10.0);

  p.SetExpr("2^3");
  CHECK(p.Eval() == 8.0);
  p.SetExpr("1<2 ? 10 : 20");
  CHECK(p.Eval() == 10.0);
  p.SetExpr("max(1,5,3)+sum(1,2,3)");
  CHECK(p.Eval() == 11.0);
  p.SetExpr("_pi");
  CHECK(std::fabs(p.Eval() - 3.141592653589793) < 1e-12);

  p.SetExpr("1+");
  bool thrown = false;
  try {
    p.Eval();
  } catch (const mu::Parser::exception_type &e) {
    thrown = true;
    CHECK(e.GetCode() == mu::ecUNEXPECTED_EOF);
  }
  CHECK(thrown);

  mu::ParserInt pi;
  pi.SetExpr("0x10+1");
  CHECK(pi.Eval() == 17);

  CHECK(mu::ParserVersion == "2.3.5 (Release)");

  // Upstream's own expression self-test; Run() returns the failure count.
  mu::Test::ParserTester tester;
  CHECK(tester.Run() == 0);

  return failures == 0 ? 0 : 1;
}
