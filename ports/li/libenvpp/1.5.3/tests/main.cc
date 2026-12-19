#include <libenvpp/env.hpp>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <unordered_map>

static int failures = 0;

#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      std::fprintf(stderr, "FAILED: %s (line %d)\n", #cond, __LINE__); \
      ++failures; \
    } \
  } while (0)

using Env = std::unordered_map<std::string, std::string>;

static bool contains(const std::string& s, std::string_view part) {
  return s.find(part) != std::string::npos;
}

int main() {
  // Prefix parsing runs on explicit maps, so inherited variables cannot interfere.

  // Success: required integer, optional double and string with defaults.
  {
    auto pre = env::prefix("CABIN");
    const auto n = pre.register_required_variable<unsigned int>("NUM_THREADS");
    const auto r = pre.register_variable<double>("RATIO");
    const auto s = pre.register_variable<std::string>("NAME");
    const auto p = pre.parse_and_validate(Env{{"CABIN_NUM_THREADS", "8"}, {"CABIN_RATIO", "0.25"}});
    CHECK(p.ok());
    CHECK(p.get(n) == 8u);
    CHECK(p.get_or(r, 1.0) == 0.25);
    CHECK(p.get_or(s, std::string("dflt")) == "dflt");
  }

  // Missing required variable plus a typo that yields a Levenshtein suggestion.
  {
    auto pre = env::prefix("CABIN");
    (void)pre.register_variable<std::string>("LOG_FILE_PATH");
    (void)pre.register_required_variable<unsigned int>("NUM_THREADS");
    const auto p = pre.parse_and_validate(Env{{"CABIN_LOG_FILEPATH", "/x"}});
    CHECK(!p.ok());
    CHECK(contains(p.error_message(), "Environment variable 'CABIN_NUM_THREADS' not set"));
    CHECK(contains(p.warning_message(), "did you mean 'CABIN_LOG_FILE_PATH'?"));
  }

  // Parse failure and range violation are errors.
  {
    auto pre = env::prefix("CABIN");
    (void)pre.register_variable<int>("COUNT");
    (void)pre.register_range<int>("LEVEL", 1, 5);
    const auto p = pre.parse_and_validate(Env{{"CABIN_COUNT", "abc"}, {"CABIN_LEVEL", "7"}});
    CHECK(!p.ok());
    CHECK(contains(p.error_message(), "CABIN_COUNT"));
    CHECK(contains(p.error_message(), "CABIN_LEVEL"));
  }

  // In range is accepted.
  {
    auto pre = env::prefix("CABIN");
    const auto l = pre.register_range<int>("LEVEL", 1, 5);
    const auto p = pre.parse_and_validate(Env{{"CABIN_LEVEL", "3"}});
    CHECK(p.ok());
    CHECK(p.get(l) == 3);
  }

  // Direct lookup reads the real process environment through the platform sources.
#ifdef _WIN32
  static_assert(LIBENVPP_PLATFORM_WINDOWS == 1 && LIBENVPP_PLATFORM_UNIX == 0);
  const std::string utf8("A\0\xe6\xb0\xb4", 5);
  const std::wstring wide(L"A\0\u6c34", 3);
  CHECK(env::detail::convert_string(utf8) == wide);
  CHECK(env::detail::convert_string(wide) == utf8);

  CHECK(_putenv_s("CABIN_LIBENVPP_REAL", "17") == 0);
  CHECK(_putenv_s("CABIN_LIBENVPP_SURELY_UNSET", "") == 0);
#else
  static_assert(LIBENVPP_PLATFORM_WINDOWS == 0 && LIBENVPP_PLATFORM_UNIX == 1);
  CHECK(setenv("CABIN_LIBENVPP_REAL", "17", 1) == 0);
  CHECK(unsetenv("CABIN_LIBENVPP_SURELY_UNSET") == 0);
#endif
  CHECK(env::get_or<int>("CABIN_LIBENVPP_SURELY_UNSET", 42) == 42);
  CHECK(env::get<int>("CABIN_LIBENVPP_REAL").value() == 17);

  if (failures == 0) std::puts("ok");
  return failures == 0 ? 0 : 1;
}
