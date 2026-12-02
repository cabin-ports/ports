#include "argparse.h"

#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      std::printf("%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                           \
    }                                                       \
  } while (0)

static argparse::ArgumentParser makeParser() {
  argparse::ArgumentParser p("prog");
  p.AddArgument(argparse::CreateNamedArgument(
      "n", "name", 1, argparse::ArgTypeCast::e_String, true));
  p.AddArgument(argparse::CreateNamedArgument(
                    "c", "count", 1, argparse::ArgTypeCast::e_int, false)
                    .SetDefault(1));
  p.AddArgument(argparse::CreateNamedArgument("i", "ids")
                    .SetType(argparse::ArgTypeCast::e_int)
                    .SetAnyNumberOfArgumentsButAtLeastOne()
                    .SetRequired(false));
  return p;
}

int main() {
  {
    auto p = makeParser();
    auto r = p.ParseArgs(std::vector<std::string>{
        "--name", "World", "--count", "3", "--ids", "4", "5", "6"});
    CHECK(r.IsArgValid());
    CHECK(r.GetAsString("name") == "World");
    CHECK(r.GetAsInt("count") == 3);
    CHECK((r.GetAsVecInt("ids") == std::vector<int>{4, 5, 6}));
  }
  {
    auto p = makeParser();
    auto r = p.ParseArgs(std::vector<std::string>{"--name", "X"});
    CHECK(r.IsArgValid());
    CHECK(r.GetAsInt("count") == 1);
  }
  {
    auto p = makeParser();
    auto r = p.ParseArgs(std::vector<std::string>{"--count", "2"});
    CHECK(!r.IsArgValid());
    CHECK(!r.GetErrorString().empty());
  }
  {
    int v = 0;
    argparse::ArgumentParser p("prog");
    p.AddArgument(argparse::CreateNamedArgument("c", "count", 1).BindTo(&v));
    auto r = p.ParseArgs(std::vector<std::string>{"--count", "7"});
    CHECK(r.IsArgValid());
    CHECK(v == 7);
  }
  return failures == 0 ? 0 : 1;
}
