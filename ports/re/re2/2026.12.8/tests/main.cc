#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#include <re2/filtered_re2.h>
#include <re2/re2.h>
#include <re2/set.h>

static int failures = 0;

static void check(bool ok, std::string_view what) {
  if (!ok) {
    std::cerr << "failed: " << what << '\n';
    ++failures;
  }
}

int main() {
  int number = 0;
  std::string word;
  check(RE2::FullMatch("ruby:1234", R"((\w+):(\d+))", &word, &number) &&
            word == "ruby" && number == 1234,
        "captured text and number");
  check(!RE2::FullMatch("n:99999999999", R"(n:(\d+))", &number),
        "a number that does not fit");

  std::string text = "yabba dabba doo";
  check(RE2::GlobalReplace(&text, "b+", "d") == 2 && text == "yada dada doo",
        "replaced matches");

  check(RE2::FullMatch("Größe", R"(\p{Lu}\pL+)"), "Unicode classes");
  check(RE2::FullMatch("ΣΊΣΥΦΟΣ", "(?i)σίσυφος"), "Unicode letters' case");

  // A backtracking matcher needs about 2^40 steps for this.
  const std::string many(40, 'a');
  check(!RE2::FullMatch(many + "b", "(a|aa|a?)*c"), "nested repetition");

  RE2::Options quiet;
  quiet.set_log_errors(false);
  const RE2 wrong("a(b", quiet);
  check(!wrong.ok() && wrong.error_code() == RE2::ErrorMissingParen,
        "a missing parenthesis");
  check(!RE2(R"((a)\1)", quiet).ok(), "a back-reference");

  RE2::Set set(RE2::DefaultOptions, RE2::UNANCHORED);
  set.Add("foo", nullptr);
  set.Add("ba[rz]", nullptr);
  set.Add("qux", nullptr);
  std::vector<int> matches;
  check(set.Compile() && set.Match("foobaz", &matches) && matches.size() == 2,
        "a set of patterns");

  re2::FilteredRE2 filtered;
  int id = -1;
  filtered.Add("hello.*world", RE2::DefaultOptions, &id);
  std::vector<std::string> atoms;
  filtered.Compile(&atoms);
  check(atoms.size() == 2, "the strings a pattern needs");
  check(filtered.FirstMatch("hello, world", {0, 1}) == id, "a filtered match");
  return failures != 0;
}
