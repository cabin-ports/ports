// C++ consumer: parse a configuration string, read each value type, look up a
// missing setting, and report a syntax error with its line.
#include <libconfig.h++>

#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__, #cond); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

int main() {
  libconfig::Config cfg;
  cfg.readString(
      "n = 7;\n"
      "ratio = 2.25;\n"
      "name = \"cabin\";\n"
      "list = [10, 20, 30];\n"
      "grp = { big = 0x7fffffffffL; };\n");

  int n = cfg.lookup("n");
  CHECK(n == 7);
  double ratio = cfg.lookup("ratio");
  CHECK(ratio == 2.25);

  std::string name;
  CHECK(cfg.lookupValue("name", name) && name == "cabin");

  const libconfig::Setting& list = cfg.lookup("list");
  CHECK(list.getLength() == 3);
  CHECK(static_cast<int>(list[1]) == 20);

  long long big = cfg.lookup("grp.big");
  CHECK(big == 0x7fffffffffLL);

  bool notFound = false;
  try {
    cfg.lookup("missing");
  } catch (const libconfig::SettingNotFoundException&) {
    notFound = true;
  }
  CHECK(notFound);

  int line = 0;
  try {
    libconfig::Config bad;
    bad.readString("a = 1;\nb = ;\n");
  } catch (const libconfig::ParseException& e) {
    line = e.getLine();
  }
  CHECK(line == 2);

  if (failures) return 1;
  std::puts("libconfig C++ ok");
  return 0;
}
