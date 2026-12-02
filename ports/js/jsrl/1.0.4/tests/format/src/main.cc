// jsrl_format.hpp's std::formatter at C++20.
#include <jsrl/jsrl.hpp>
#include <jsrl/jsrl_format.hpp>

#include <cstdio>
#include <format>
#include <sstream>
#include <string>

int main() {
  std::istringstream in(R"({"a":[1,true,null],"b":"x"})");
  jsrl::Json json;
  in >> json;
  const std::string text = std::format("{}", json);
  if (text != R"({"a":[1,true,null],"b":"x"})") {
    std::fprintf(stderr, "unexpected: %s\n", text.c_str());
    return 1;
  }
  return 0;
}
