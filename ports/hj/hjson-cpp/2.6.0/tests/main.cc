#include <hjson.h>

#include <cstdio>
#include <string>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
                   #cond);                                                     \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

int main() {
  const std::string text = R"(
{
  # a comment
  name: hello world
  rate: 1000
  ratio: 2.5
  flag: true
  list: [
    foo
    "bar baz"
    3
  ]
}
)";
  Hjson::Value v = Hjson::Unmarshal(text);
  CHECK(v.type() == Hjson::Type::Map);
  CHECK(v.size() == 5);
  CHECK(v["name"].type() == Hjson::Type::String);
  CHECK(std::string(v["name"]) == "hello world");
  CHECK(v["rate"].type() == Hjson::Type::Int64);
  CHECK(int(v["rate"]) == 1000);
  CHECK(v["ratio"].type() == Hjson::Type::Double);
  CHECK(double(v["ratio"]) == 2.5);
  CHECK(v["flag"].type() == Hjson::Type::Bool);
  CHECK(bool(v["flag"]));
  CHECK(v["list"].type() == Hjson::Type::Vector);
  CHECK(v["list"].size() == 3);
  CHECK(std::string(v["list"][0]) == "foo");
  CHECK(std::string(v["list"][1]) == "bar baz");
  CHECK(int(v["list"][2]) == 3);
  CHECK(!v["missing"].defined());

  Hjson::Value built;
  built["title"] = "cabin";
  built["count"] = 42;
  built["pi"] = 3.25;
  built["on"] = false;
  built["tags"] = Hjson::Value(Hjson::Type::Vector);
  built["tags"].push_back("a");
  built["tags"].push_back(7);
  const std::string out = Hjson::Marshal(built);
  Hjson::Value back = Hjson::Unmarshal(out);
  CHECK(back.size() == 5);
  CHECK(back["title"] == "cabin");
  CHECK(int(back["count"]) == 42);
  CHECK(double(back["pi"]) == 3.25);
  CHECK(back["on"].type() == Hjson::Type::Bool);
  CHECK(!bool(back["on"]));
  CHECK(back["tags"].size() == 2);
  CHECK(back["tags"][0] == "a");
  CHECK(int(back["tags"][1]) == 7);
  CHECK(back.deep_equal(built));
  CHECK(Hjson::MarshalJson(built).find("\"count\": 42") != std::string::npos);

  bool threw = false;
  try {
    Hjson::Unmarshal("{ key: [1, 2 }");
  } catch (const Hjson::syntax_error&) {
    threw = true;
  }
  CHECK(threw);

  return failures == 0 ? 0 : 1;
}
