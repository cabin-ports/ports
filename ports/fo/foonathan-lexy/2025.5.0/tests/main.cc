#include <lexy/action/parse.hpp>
#include <lexy/callback/container.hpp>
#include <lexy/code_point.hpp>
#include <lexy/dsl.hpp>
#include <lexy/input/file.hpp>
#include <lexy/input/string_input.hpp>
#include <lexy_ext/report_error.hpp>

#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace dsl = lexy::dsl;

namespace {

struct int_list {
  static constexpr auto rule =
      dsl::list(dsl::integer<int>, dsl::sep(dsl::comma)) + dsl::eof;
  static constexpr auto value = lexy::as_list<std::vector<int>>;
};

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAILED: %s\n", what);
    ++failures;
  }
}

}  // namespace

int main() {
  const std::vector<int> expected{1, 22, 333};

  auto ok = lexy::parse<int_list>(lexy::zstring_input("1,22,333"),
                                  lexy_ext::report_error);
  check(ok.is_success() && ok.has_value() && ok.value() == expected,
        "parse 1,22,333");

  auto bad = lexy::parse<int_list>(lexy::zstring_input("1;2"),
                                   lexy_ext::report_error);
  check(bad.is_error() && bad.error_count() == 1, "malformed input: 1 error");

  using lexy::code_point;
  check(code_point('A').general_category() == code_point::Lu, "A is Lu");
  check(code_point('a').general_category() == code_point::Ll, "a is Ll");
  check(code_point('5').general_category() == code_point::Nd, "5 is Nd");
  check(code_point(0x20AC).general_category() == code_point::Sc, "euro is Sc");
  check(code_point(0x4E2D).general_category() == code_point::Lo, "CJK is Lo");
  check(code_point(0x0378).general_category() == code_point::Cn,
        "U+0378 is unassigned");
  check(lexy::simple_case_fold(code_point('A')) == code_point('a'), "fold A");
  check(lexy::simple_case_fold(code_point(0xC0)) == code_point(0xE0),
        "fold A-grave");
  check(lexy::simple_case_fold(code_point(0x3A3)) == code_point(0x3C3),
        "fold Sigma");
  check(lexy::simple_case_fold(code_point(0x1E9E)) == code_point(0xDF),
        "fold capital sharp s");
  check(lexy::simple_case_fold(code_point('z')) == code_point('z'),
        "fold z is identity");

  const std::string path =
      (std::filesystem::temp_directory_path() / "cabin-lexy-consumer-test.txt")
          .string();
  std::FILE* f = std::fopen(path.c_str(), "wb");
  check(f != nullptr, "create test file");
  if (f != nullptr) {
    std::fputs("1,22,333", f);
    std::fclose(f);

    auto file = lexy::read_file<lexy::utf8_char_encoding>(path.c_str());
    check(static_cast<bool>(file), "read_file succeeds");
    if (file) {
      check(file.buffer().size() == 8, "buffer size");
      auto parsed = lexy::parse<int_list>(file.buffer(), lexy_ext::report_error);
      check(parsed.is_success() && parsed.has_value() &&
                parsed.value() == expected,
            "parse file contents");
    }
    std::remove(path.c_str());
  }

  auto missing = lexy::read_file<lexy::utf8_char_encoding>(
      "lexy_consumer_test_missing.txt");
  check(!missing && missing.error() == lexy::file_error::file_not_found,
        "missing file is file_not_found");

  if (failures == 0) std::puts("lexy consumer test passed");
  return failures == 0 ? 0 : 1;
}
