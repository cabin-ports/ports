#include <dpetkov-semver/semver.hpp>

#include <cstdio>
#include <stdexcept>
#include <vector>

static int failures;

#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                                 \
    }                                                             \
  } while (0)

int main() {
  using namespace semver;

  Version v("1.1.0+build");
  CHECK(v.next_major().to_string() == "2.0.0");
  CHECK(v.next_minor().to_string() == "1.2.0");
  CHECK(v.next_patch().to_string() == "1.1.1");

  CHECK(compare("1.0.0-alpha", "1.0.0") < 0);
  CHECK(compare("1.0.1", "1.0.0") > 0);
  CHECK(compare("1.2.3", "1.2.3") == 0);

  CHECK(match(">=1.0.0,<2.0.0", "1.5.2"));
  CHECK(!match(">=1.0.0,<2.0.0", "2.0.0"));

  std::vector<Version> all{Version("1.0.0"), Version("1.2.5"), Version("1.9.9"),
                           Version("2.0.0")};
  auto best = SimpleSpec("<2.0.0").select(all);
  CHECK(best && best->to_string() == "1.9.9");
  auto caret = NpmSpec("^1.2.0").select(all);
  CHECK(caret && caret->to_string() == "1.9.9");
  CHECK(!NpmSpec(">=3.0.0").select(all));

  CHECK(Version::coerce("1.2").to_string() == "1.2.0");
  CHECK(Version::validate("1.2.3-rc.1"));
  CHECK(!Version::validate("1.2"));

  bool threw = false;
  try {
    Version bad("not-a-version");
  } catch (const std::invalid_argument&) {
    threw = true;
  }
  CHECK(threw);

  return failures ? 1 : 0;
}
