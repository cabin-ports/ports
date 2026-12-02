#include <hps.h>

#include <cstdio>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

}  // namespace

int main() {
  // Element count 3, then zigzag varints 44, 666, 8887.
  const std::vector<int> ints{22, 333, -4444};
  const std::string bytes = hps::to_string(ints);
  check(bytes == std::string("\x03\x2C\x9A\x05\xB7\x45", 6), "int vector bytes");
  check(hps::from_string<std::vector<int>>(bytes) == ints, "int vector round trip");

  std::vector<int> out;
  hps::from_string(bytes, out);
  check(out == ints, "from_string into a reference");

  const std::map<std::string, std::vector<double>> m{
      {"pi", {3.5, -0.25}}, {"empty", {}}, {"one", {1e300}}};
  check((hps::from_string<std::map<std::string, std::vector<double>>>(
             hps::to_string(m)) == m),
        "map of vectors round trip");

  const std::vector<std::vector<std::string>> nested{
      {"a", "bc"}, {}, {"", std::string(300, 'x')}};
  check(hps::from_string<std::vector<std::vector<std::string>>>(
            hps::to_string(nested)) == nested,
        "nested string vectors round trip");

  std::stringstream ss;
  hps::to_stream(ints, ss);
  check(ss.str() == bytes, "to_stream bytes");
  check(hps::from_stream<std::vector<int>>(ss) == ints, "from_stream round trip");

  return failures == 0 ? 0 : 1;
}
