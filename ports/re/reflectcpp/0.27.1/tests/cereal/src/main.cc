#include <rfl.hpp>
#include <rfl/cereal.hpp>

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
  const std::vector<char> bytes = rfl::cereal::write(homer);

  const auto back = rfl::cereal::read<Person>(bytes);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  // The archive cut short by a byte is an error.
  const std::vector<char> cut(bytes.begin(), bytes.end() - 1);
  CHECK(!rfl::cereal::read<Person>(cut));

  std::puts("cereal ok");
  return 0;
}
