#include <rfl.hpp>
#include <rfl/cbor.hpp>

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
  const std::vector<char> bytes = rfl::cbor::write(homer);
  // RFC 8949: an indefinite-length map of text keys, 45 as a one-byte uint.
  const std::vector<unsigned char> expected = {
      0xbf, 0x64, 'n', 'a', 'm', 'e', 0x65, 'H', 'o', 'm', 'e', 'r',
      0x63, 'a', 'g', 'e', 0x18, 45, 0x64, 't', 'a', 'g', 's',
      0x82, 0x61, 'a', 0x61, 'b', 0xff,
  };
  CHECK(std::vector<unsigned char>(bytes.begin(), bytes.end()) == expected);

  const auto back = rfl::cbor::read<Person>(bytes);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  CHECK(!rfl::cbor::read<Person>(
      rfl::cbor::write(Wrong{.name = "Bart", .age = "ten", .tags = {}})));

  std::puts("cbor ok");
  return 0;
}
