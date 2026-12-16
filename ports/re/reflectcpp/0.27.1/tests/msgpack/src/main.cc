#include <rfl.hpp>
#include <rfl/msgpack.hpp>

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
  const std::vector<char> bytes = rfl::msgpack::write(homer);
  // The MessagePack spec: a fixmap of fixstr keys, 45 as a positive fixint.
  const std::vector<unsigned char> expected = {
      0x83, 0xa4, 'n', 'a', 'm', 'e', 0xa5, 'H', 'o', 'm', 'e', 'r',
      0xa3, 'a', 'g', 'e', 45, 0xa4, 't', 'a', 'g', 's',
      0x92, 0xa1, 'a', 0xa1, 'b',
  };
  CHECK(std::vector<unsigned char>(bytes.begin(), bytes.end()) == expected);

  const auto back = rfl::msgpack::read<Person>(bytes);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  CHECK(!rfl::msgpack::read<Person>(
      rfl::msgpack::write(Wrong{.name = "Bart", .age = "ten", .tags = {}})));

  std::puts("msgpack ok");
  return 0;
}
