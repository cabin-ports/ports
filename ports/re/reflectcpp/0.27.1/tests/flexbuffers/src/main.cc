#include <rfl.hpp>
#include <rfl/flexbuf.hpp>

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
  const std::vector<char> bytes = rfl::flexbuf::write(homer);

  const auto back = rfl::flexbuf::read<Person>(bytes);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  CHECK(!rfl::flexbuf::read<Person>(
      rfl::flexbuf::write(Wrong{.name = "Bart", .age = "ten", .tags = {}})));

  std::puts("flexbuf ok");
  return 0;
}
