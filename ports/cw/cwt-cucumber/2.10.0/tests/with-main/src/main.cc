// Links the cucumber target, whose main() is upstream's src/main.cpp.  The
// probe runs without arguments, for which that main prints the help screen
// and exits 0, so this file sends stdout to a file before main and checks
// the screen once main has returned.
#include "cucumber.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

namespace {

std::string output_path() {
  return (std::filesystem::temp_directory_path() / "cwt-cucumber-with-main.txt").string();
}

void check_help_screen() {
  std::cout.flush();
  std::fflush(stdout);
  std::ifstream in(output_path());
  const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  // The file stays: stdout still holds it open, and Windows refuses to delete it.
  if (text.find("CWT-Cucumber 2.10: A C++ Cucumber Interpreter") == std::string::npos ||
      text.find("--steps-catalog-json") == std::string::npos) {
    std::fprintf(stderr, "FAIL: help screen:\n%s\n", text.c_str());
    std::_Exit(EXIT_FAILURE);
  }
  std::fputs("cwt-cucumber with-main probe: ok\n", stderr);
}

[[maybe_unused]] const bool redirected = [] {
  if (std::freopen(output_path().c_str(), "w", stdout) == nullptr ||
      std::atexit(check_help_screen) != 0) {
    std::fputs("FAIL: cannot capture stdout\n", stderr);
    std::_Exit(EXIT_FAILURE);
  }
  return true;
}();

}  // namespace
