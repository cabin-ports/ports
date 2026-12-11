#include <CLI/CLI.hpp>

#include <cstdio>
#include <string>
#include <vector>

int main() {
  CLI::App app{"test"};
  int count = 0;
  std::string name;
  bool verbose = false;
  std::vector<std::string> files;
  app.add_option("-c,--count", count)->required();
  app.add_option("--name", name);
  app.add_flag("-v,--verbose", verbose);
  app.add_option("files", files);

  try {
    const char* argv[] = {"prog", "a.txt", "--name=cabin", "-v", "--count", "7", "b.txt"};
    app.parse(7, argv);
  } catch (const CLI::ParseError& e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
  }
  if (count != 7 || name != "cabin" || !verbose) return 2;
  if (files.size() != 2 || files[0] != "a.txt" || files[1] != "b.txt") return 3;

  CLI::App bad{"bad"};
  int n = 0;
  bad.add_option("-n", n);
  try {
    const char* argv[] = {"prog", "-n", "notanumber"};
    bad.parse(3, argv);
    return 4;
  } catch (const CLI::ConversionError&) {
  } catch (const CLI::ParseError&) {
    return 5;
  }
  return 0;
}
