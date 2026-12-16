#include <rfl.hpp>
#include <rfl/yaml.hpp>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,       \
                   __LINE__, #cond);                                    \
      std::exit(1);                                                     \
    }                                                                   \
  } while (0)

struct Person {
  std::string name;
  int age;
  std::vector<std::string> tags;
};

int main() {
  const Person homer{.name = "Homer", .age = 45, .tags = {"a", "b"}};
  const std::string text = rfl::yaml::write(homer);
  CHECK(text == "name: Homer\nage: 45\ntags:\n  - a\n  - b");

  const auto back = rfl::yaml::read<Person>(text);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  // A missing field and a field of the wrong type are errors.
  CHECK(!rfl::yaml::read<Person>(std::string("name: Bart\ntags: []\n")));
  CHECK(!rfl::yaml::read<Person>(
      std::string("name: Bart\nage: ten\ntags: []\n")));

  std::puts("yaml ok");
  return 0;
}
