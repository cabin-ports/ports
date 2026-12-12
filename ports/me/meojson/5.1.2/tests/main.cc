#include <meojson/json.hpp>

#include <cstdio>
#include <string>

#define CHECK(c)                                                    \
  do {                                                              \
    if (!(c)) {                                                     \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);  \
      return 1;                                                     \
    }                                                               \
  } while (0)

struct S {
  int x = 7;
  std::string name = "n";
  MEO_JSONIZATION(x, name);
};

int main() {
  auto r = json::parse(R"({"b": [1, 2, 3], "a": "xy", "n": {"t": true, "z": null}})");
  CHECK(r);
  CHECK((*r)["b"].as_array().size() == 3);
  CHECK((*r)["b"].as_array()[1].as_integer() == 2);
  CHECK((*r)["a"].as_string() == "xy");
  CHECK((*r)["n"]["t"].as_boolean());
  CHECK((*r)["n"]["z"].is_null());
  CHECK(r->to_string() == R"({"a":"xy","b":[1,2,3],"n":{"t":true,"z":null}})");

  auto num = json::parse("[-12, 3.5e2, 0.25]");
  CHECK(num);
  CHECK((*num)[0].as_integer() == -12);
  CHECK((*num)[1].as_double() == 350.0);
  CHECK((*num)[2].as_double() == 0.25);

  auto esc = json::parse(R"(["a\"b\\c\n\u00e9"])");
  CHECK(esc);
  CHECK((*esc)[0].as_string() == "a\"b\\c\n\xC3\xA9");
  CHECK(esc->to_string() == R"(["a\"b\\c\n)" "\xC3\xA9\"]");

  CHECK(!json::parse(R"({"a":})"));
  CHECK(!json::parse("[1, 2"));

  json::value j;
  j["answer"]["everything"] = 42;
  j["list"] = std::vector<int>{1, 2};
  CHECK(j.to_string() == R"({"answer":{"everything":42},"list":[1,2]})");

  json::value sj = S{};
  CHECK(sj.to_string() == R"({"name":"n","x":7})");
  S back = (S)json::parse(R"({"name":"m","x":9})").value();
  CHECK(back.x == 9 && back.name == "m");
  return 0;
}
