#include <fkYAML/node.hpp>

#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                \
    }                                                            \
  } while (0)

int main() {
  const std::string yaml = R"(
project: fkYAML
required C++ version: 11
works on:
  - Linux
  - macOS
)";
  auto node = fkyaml::node::deserialize(yaml);

  CHECK(node["project"].get_value<std::string>() == "fkYAML");
  CHECK(node["required C++ version"].get_value<int>() == 11);
  CHECK(node.at("works on").size() == 2);
  CHECK(node.at("works on")[1].get_value<std::string>() == "macOS");

  node["maintainer"] = "fktn-k";
  node.at("works on").as_seq().emplace_back("Windows");
  CHECK(node.at("works on").size() == 3);
  CHECK(fkyaml::node::serialize(node) ==
        "maintainer: fktn-k\n"
        "project: fkYAML\n"
        "\"required C++ version\": 11\n"
        "\"works on\":\n"
        "  - Linux\n"
        "  - macOS\n"
        "  - Windows\n");

  bool threw = false;
  try {
    fkyaml::node::deserialize("foo: [1, 2");
  } catch (const fkyaml::exception&) {
    threw = true;
  }
  CHECK(threw);

  return failures == 0 ? 0 : 1;
}
