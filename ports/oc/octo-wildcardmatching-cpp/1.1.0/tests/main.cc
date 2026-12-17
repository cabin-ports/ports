#include <octo-wildcardmatching-cpp/wildcard-path-matcher.hpp>

int main() {
  octo::wildcardmatching::WildcardPathMatcher matcher;
  if (!matcher.validate_wildcard_path("**") ||
      matcher.validate_wildcard_path("foo**.txt"))
    return 1;

  matcher.add_wildcard_path("foo*.txt");
  if (!matcher.has_match("foo7.txt") || matcher.has_match("foo.cc") ||
      matcher.has_match("foo7.csv"))
    return 2;

  matcher.clean_wildcard_paths();
  if (matcher.has_match("foo7.txt")) return 3;
  return 0;
}
