#include <rfl.hpp>
#include <rfl/ubjson.hpp>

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

// Person with "age" holding a string.
struct Wrong {
  std::string name;
  std::string age;
  std::vector<std::string> tags;
};

int main() {
  const Person homer{.name = "Homer", .age = 45, .tags = {"a", "b"}};
  const std::vector<char> bytes = rfl::ubjson::write(homer);
  // UBJSON: counted containers, uint8 lengths, 45 as a uint8.
  const std::vector<unsigned char> expected = {
      '{', '#', 'U', 3, 'U', 4, 'n', 'a', 'm', 'e', 'S', 'U', 5, 'H', 'o',
      'm', 'e', 'r', 'U', 3, 'a', 'g', 'e', 'U', 45, 'U', 4, 't', 'a', 'g',
      's', '[', '#', 'U', 2, 'S', 'U', 1, 'a', 'S', 'U', 1, 'b',
  };
  CHECK(std::vector<unsigned char>(bytes.begin(), bytes.end()) == expected);

  const auto back = rfl::ubjson::read<Person>(bytes);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  CHECK(!rfl::ubjson::read<Person>(
      rfl::ubjson::write(Wrong{.name = "Bart", .age = "ten", .tags = {}})));

  std::puts("ubjson ok");
  return 0;
}
