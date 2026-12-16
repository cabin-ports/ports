#include <rfl.hpp>
#include <rfl/toml.hpp>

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
  const std::string text = rfl::toml::write(homer);
  CHECK(text == "age = 45\nname = 'Homer'\ntags = [ 'a', 'b' ]");

  const auto back = rfl::toml::read<Person>(text);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  // A missing field and a field of the wrong type are errors.
  CHECK(!rfl::toml::read<Person>("name = 'Bart'\ntags = []\n"));
  CHECK(!rfl::toml::read<Person>("age = 'ten'\nname = 'Bart'\ntags = []\n"));

  std::puts("toml ok");
  return 0;
}
