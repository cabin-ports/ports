#include <jsrl/jsrl.hpp>

#include <cstdio>
#include <map>
#include <sstream>
#include <string>

namespace {

int failures = 0;

void check(bool ok, const char* expr, int line) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, expr);
    ++failures;
  }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

}  // namespace

int main() {
  using jsrl::Json;

  // A commented document re-encodes without the comments, keys sorted.
  std::istringstream iss(R"JSON(
    { /* leading */ "list" // trailing line comment
        : [ 1, /* mid */ "two", 3.5 ], // after the list
      "gone" : null /* last */ }
)JSON");
  Json doc;
  iss >> doc;
  std::ostringstream oss;
  oss << doc;
  CHECK(oss.str() == R"JSON({"gone":null,"list":[1,"two",3.5]})JSON");

  // Typed accessors on an object.
  std::istringstream in(R"({"name":"John","age":-30,"active":true})");
  Json obj;
  in >> obj;
  CHECK(obj["name"].as_string() == "John");
  CHECK(obj["age"].as_number_sint() == -30);
  CHECK(obj["active"].as_bool());
  CHECK(obj.has_key("name") && !obj.has_key("country"));
  CHECK(obj.get_string("country", "US") == "US");
  CHECK(obj.get_string("name", "US") == "John");
  bool threw = false;
  try {
    (void)obj["country"];
  } catch (const Json::ObjectKeyError&) {
    threw = true;
  }
  CHECK(threw);

  // A map encodes with its keys in order.
  std::map<std::string, Json> m;
  m["b"] = Json(2);
  m["a"] = Json("x\"y");
  std::ostringstream out;
  out << Json(m);
  CHECK(out.str() == R"({"a":"x\"y","b":2})");

  // A malformed document throws the documented exception.
  std::istringstream bad("{\"a\":}");
  bad.exceptions(std::ios::failbit);
  Json parsed;
  threw = false;
  try {
    bad >> parsed;
  } catch (const Json::ParseError&) {
    threw = true;
  }
  CHECK(threw);

  return failures == 0 ? 0 : 1;
}
