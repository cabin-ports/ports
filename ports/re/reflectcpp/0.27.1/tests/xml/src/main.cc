#include <rfl.hpp>
#include <rfl/xml.hpp>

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
  const std::string text = rfl::xml::write(homer);
  CHECK(text ==
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<Person>\n"
        "    <name>Homer</name>\n"
        "    <age>45</age>\n"
        "    <tags>a</tags>\n"
        "    <tags>b</tags>\n"
        "</Person>\n");

  const auto back = rfl::xml::read<Person>(text);
  CHECK(back);
  CHECK(back->name == "Homer");
  CHECK(back->age == 45);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  // A missing field and a field of the wrong type are errors.
  CHECK(!rfl::xml::read<Person>("<Person><name>Bart</name></Person>"));
  CHECK(!rfl::xml::read<Person>(
      "<Person><name>Bart</name><age>ten</age></Person>"));

  std::puts("xml ok");
  return 0;
}
