#include <miniscript.h>

#include <cstdio>
#include <string>

using namespace MiniScript;

static std::string out;
static std::string err;

static void Out(String s, Boolean lineBreak) {
  out += s.c_str();
  if (lineBreak) out += '\n';
}

static void Err(String s, Boolean lineBreak) {
  err += s.c_str();
  if (lineBreak) err += '\n';
}

static int failures = 0;

static void Check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\nout: [%s]\nerr: [%s]\n", what, out.c_str(), err.c_str());
    ++failures;
  }
}

int main() {
  GCManager::Init();
  value_init_constants();
  ErrorTypes::Init();

  // A host intrinsic, called from the script below.
  Intrinsic twice = Intrinsic::Create("twice");
  twice.AddParam("x", Value(0));
  twice.set_Code([](Context context, IntrinsicResult) -> IntrinsicResult {
    return IntrinsicResult(Value(context.GetArg(0).DoubleValue() * 2));
  });

  Interpreter in = Interpreter::New();
  in.set_standardOutput(&Out);
  in.set_errorOutput(&Err);
  in.Reset(
      "x = 6 * 7\n"
      "print x\n"
      "print \"ab\" * 3\n"
      "lst = [3, 1, 4, 1, 5, 9]\n"
      "lst.sort\n"
      "print lst\n"
      "f = function(n)\n"
      "  if n < 2 then return n\n"
      "  return f(n - 1) + f(n - 2)\n"
      "end function\n"
      "print f(20)\n"
      "m = {\"a\": 1}\n"
      "m.b = twice(21)\n"
      "print m.b + m.a\n"
      "print version.miniscript\n");
  in.Compile();
  in.RunUntilDone();
  Check(in.Done(), "script finished");
  Check(out == "42\nababab\n[1, 1, 3, 4, 5, 9]\n6765\n43\n2.0.0\n", "output");
  Check(err.empty(), "no error output");
  Check(in.Error().IsNull(), "no error value");
  Check(in.GetGlobalValue("x").DoubleValue() == 42, "global x");

  // A fresh interpreter for a compile error.
  out.clear();
  err.clear();
  Interpreter bad = Interpreter::New();
  bad.set_standardOutput(&Out);
  bad.set_errorOutput(&Err);
  bad.Reset("x = 1\nprint \"abc\n");
  bad.Compile();
  Check(err == "Compiler Error: missing closing quote (\") [line 2]\n", "compile error text");
  Check(!bad.Error().IsNull(), "compile error value");
  Check(out.empty(), "nothing printed after a compile error");

  if (failures != 0) return 1;
  std::puts("miniscript: all checks passed");
  return 0;
}
