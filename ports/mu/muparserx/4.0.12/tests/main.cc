#include <cmath>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "mpParser.h"
#include "mpTest.h"

using namespace mup;

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond);             \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

int main() {
  ParserX p;
  Value a(2.0);
  p.DefineVar("a", Variable(&a));
  p.DefineConst("base", Value(10.0));

  p.SetExpr("a*3+base-sin(0)");
  CHECK(p.Eval().GetFloat() == 16.0);
  a = Value(5.0);
  CHECK(p.Eval().GetFloat() == 25.0);

  p.SetExpr("1<2 ? 10 : 20");
  CHECK(p.Eval().GetFloat() == 10.0);

  p.SetExpr("strlen(toupper(\"abcde\"))");
  CHECK(p.Eval().GetFloat() == 5.0);
  p.SetExpr("toupper(\"hello \")//\"world\"");
  CHECK(p.Eval().GetString() == "HELLO world");

  p.SetExpr("sqrt(i*i)");
  const cmplx_type c = p.Eval().GetComplex();
  CHECK(std::fabs(c.real()) < 1e-12 && std::fabs(c.imag() - 1.0) < 1e-12);

  p.SetExpr("{1,2,3}*2");
  const IValue &v = p.Eval();
  CHECK(v.GetRows() == 1 && v.GetCols() == 3);
  CHECK(v.GetArray().At(0, 2).GetFloat() == 6.0);

  p.SetExpr("1+");
  bool thrown = false;
  try {
    p.Eval();
  } catch (const ParserError &e) {
    thrown = true;
    CHECK(e.GetCode() == ecUNEXPECTED_EOF);
  }
  CHECK(thrown);

  // Run() reports only on the console stream.
  std::ostringstream out;
  std::streambuf *old = std::cout.rdbuf(out.rdbuf());
  ParserTester().Run();
  std::cout.rdbuf(old);
  CHECK(out.str().find("Test passed") != std::string::npos);
  CHECK(out.str().find("failed") == std::string::npos);

  return failures != 0;
}
