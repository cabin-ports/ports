#include <korgorusze/CLI.h>

#include <cstdio>
#include <optional>
#include <string_view>

namespace korg = korgorusze;

static int failures = 0;

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                \
    }                                                            \
  } while (0)

int main() {
  std::string_view path;
  std::optional<int> another;
  bool flag = false;

  auto cli = korg::Command<"t">{}.add(
      korg::Flag<"flag">{}.shortFlag<'f'>().set(flag),
      korg::Argument<"path", std::string_view>{}.longFlag<"path">().set(path),
      korg::Argument<"another", int>{}
          .longFlag<"another">()
          .shortFlag<'a'>()
          .optional()
          .set(another));

  CHECK(cli.parse("--path '/p/f' -f -a 243"));
  CHECK(path == "/p/f");
  CHECK(flag);
  CHECK(another == 243);

  // Variables reset on each parse.
  CHECK(cli.parse("--path x"));
  CHECK(path == "x");
  CHECK(!flag);
  CHECK(!another.has_value());

  CHECK(cli.parse("-a 243").status() == korg::CliStatusEnum::MissingArgument);
  CHECK(cli.parse("--path x -a nope").hasError());
  CHECK(cli.parse("--path x -a 1 --bogus y").status() ==
        korg::CliStatusEnum::UnknownArgument);

  char arg0[] = "t";
  char arg1[] = "--path";
  char arg2[] = "q";
  char* argv[] = {arg0, arg1, arg2};
  CHECK(cli.parse(3, argv));
  CHECK(path == "q");

  if (failures == 0) std::puts("ok");
  return failures == 0 ? 0 : 1;
}
