#include <rfl.hpp>
#include <rfl/json.hpp>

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

namespace app {

enum class Color { red, green, blue };

// Flag values above enchantum's default range of +-256.
enum class Mode { read = 512, write = 1024, exec = 2048 };

inline Mode operator|(Mode a, Mode b) {
  return static_cast<Mode>(static_cast<int>(a) | static_cast<int>(b));
}

struct File {
  Mode mode;
};

struct Person {
  rfl::Rename<"firstName", std::string> first_name;
  int age;
  Color color;
  std::vector<std::string> tags;
};

using Login = rfl::Validator<std::string,
                             rfl::PatternValidator<"^[a-z]+$", "lowercase">>;

struct Account {
  Login login;
};

struct Shape {
  double width;
};

}  // namespace app

int main() {
  // Field names come from reflection, the renamed one from rfl::Rename, and
  // the enumerator name from enchantum.
  const app::Person homer{.first_name = "Homer",
                          .age = 45,
                          .color = app::Color::green,
                          .tags = {"a", "b"}};
  const std::string json = rfl::json::write(homer);
  CHECK(json ==
        R"({"firstName":"Homer","age":45,"color":"green","tags":["a","b"]})");

  const auto back = rfl::json::read<app::Person>(json);
  CHECK(back);
  CHECK(back->first_name() == "Homer");
  CHECK(back->age == 45);
  CHECK(back->color == app::Color::green);
  CHECK(back->tags == std::vector<std::string>({"a", "b"}));

  const auto bart = rfl::json::read<app::Person>(
      R"({"firstName":"Bart","age":10,"color":"blue","tags":[]})");
  CHECK(bart);
  CHECK(bart->color == app::Color::blue);
  CHECK(bart->tags.empty());

  // A missing field and an unknown enumerator are errors.
  CHECK(!rfl::json::read<app::Person>(R"({"age":1})"));
  CHECK(!rfl::json::read<app::Person>(
      R"({"firstName":"Lisa","age":8,"color":"purple","tags":[]})"));

  // A flag enum is written as the names of its set flags.
  const std::string file =
      rfl::json::write(app::File{.mode = app::Mode::read | app::Mode::exec});
  CHECK(file == R"({"mode":"read|exec"})");
  const auto file_back = rfl::json::read<app::File>(file);
  CHECK(file_back);
  CHECK(file_back->mode == (app::Mode::read | app::Mode::exec));

  // The pattern is matched by ctre.
  const auto ok = rfl::json::read<app::Account>(R"({"login":"homer"})");
  CHECK(ok);
  CHECK(ok->login.value() == "homer");
  const auto bad = rfl::json::read<app::Account>(R"({"login":"Homer1"})");
  CHECK(!bad);
  CHECK(bad.error().what().find("did not match format 'lowercase'") !=
        std::string::npos);

  // rfl::Generic and the JSON schema writer are compiled into the library.
  const auto generic =
      rfl::json::read<rfl::Generic>(R"({"x":[1,2.5,"s",null,true]})");
  CHECK(generic);
  const auto object = generic->to_object();
  CHECK(object);
  const auto x = object->get("x").and_then(rfl::to_array);
  CHECK(x);
  CHECK(x->size() == 5);
  CHECK((*x)[0].to_int().value() == 1);
  CHECK((*x)[1].to_double().value() == 2.5);
  CHECK((*x)[2].to_string().value() == "s");
  CHECK((*x)[3].is_null());
  CHECK((*x)[4].to_bool().value());
  CHECK(rfl::json::write(*generic) == R"({"x":[1,2.5,"s",null,true]})");

  CHECK(rfl::json::to_schema<app::Shape>() ==
        R"({"$schema":"https://json-schema.org/draft/2020-12/schema",)"
        R"("$ref":"#/$defs/app__Shape","$defs":{"app__Shape":)"
        R"({"type":"object","properties":{"width":{"type":"number"}},)"
        R"("required":["width"]}}})");

  std::puts("reflectcpp ok");
  return 0;
}
