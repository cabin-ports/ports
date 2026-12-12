#include <args/parser.hpp>

#include <cstdio>
#include <string>
#include <type_traits>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

static_assert(LIBARGS_VERSION_MAJOR == 0 && LIBARGS_VERSION_MINOR == 12 &&
                  LIBARGS_VERSION_PATCH == 3,
              "version.hpp numbers");

struct result {
  bool sum = false;
  bool verbose = false;
  int level = 0;
  std::string output;
  std::vector<int> integers;
  std::vector<std::string> rest;  // copied: argv does not outlive run()
};

// Parses argv (argv[0] is the program name) with the parser the options below
// describe.  Only inputs that parse cleanly: a parse error calls std::exit.
result run(std::vector<const char *> argv,
           args::parser::unknown_action unknown = args::parser::exclusive_parser) {
  static const args::null_translator tr;
  result r;
  args::parser p{"test",
                 args::from_main(static_cast<int>(argv.size()),
                                 const_cast<char **>(argv.data())),
                 &tr};
  p.set<std::true_type>(r.sum, "sum", "s").opt();
  p.set<std::true_type>(r.verbose, "v").opt();
  p.arg(r.level, "level", "l").opt();
  p.arg(r.output, "output", "o").opt();
  p.arg(r.integers).meta("N");
  auto rest = p.parse(unknown);
  for (unsigned i = 0; i < rest.size(); i++) {
    r.rest.emplace_back(rest[i]);
  }
  return r;
}

}  // namespace

int main() {
  check(std::string(LIBARGS_VERSION_STR) == "0.12.3" &&
            std::string(LIBARGS_VERSION_STR_SHORT) == "0.12" &&
            std::string(LIBARGS_NAME) == "libargs" &&
            std::string(LIBARGS_VERSION_STABILITY).empty(),
        "version.hpp strings");
  check(args::version.major == 0 && args::version.minor == 12 &&
            args::version.patch == 3 &&
            std::string(args::version_t::string_ui) == "0.12.3",
        "args::version");

#ifdef _WIN32
  const char *path = "dir\\prog";
#else
  const char *path = "dir/prog";
#endif
  check(args::arglist::program_name(path) == "prog" &&
            args::arglist::program_name("prog") == "prog",
        "program_name strips the directory");

  {
    auto r = run({"prog", "--sum", "1", "2", "3"});
    check(r.sum && !r.verbose, "long flag sets its value");
    check((r.integers == std::vector<int>{1, 2, 3}),
          "positionals convert to integers");
    check(r.rest.empty(), "nothing is left over");
  }
  {
    auto r = run({"prog", "-s", "--level=7", "-o", "out.txt", "4"});
    check(r.sum, "short flag");
    check(r.level == 7, "--name=value");
    check(r.output == "out.txt", "short option takes the next argument");
    check((r.integers == std::vector<int>{4}), "positional after options");
  }
  {
    auto r = run({"prog", "-svl5", "-oabc", "9", "--output", "x", "8"});
    check(r.sum && r.verbose, "grouped short flags");
    check(r.level == 5, "short option with an attached value");
    check(r.output == "x", "the last occurrence of an option wins");
    check((r.integers == std::vector<int>{9, 8}),
          "positionals interleaved with options");
  }
  {
    auto r = run({"prog", "1", "--bogus", "2"}, args::parser::allow_subcommands);
    check((r.integers == std::vector<int>{1}), "stops at an unknown option");
    check((r.rest == std::vector<std::string>{"--bogus", "2"}),
          "the unparsed arguments are returned");
  }

  if (failures != 0) {
    return 1;
  }
  std::printf("mbits-args %s: parsed argument vectors\n", LIBARGS_VERSION_STR);
  return 0;
}
