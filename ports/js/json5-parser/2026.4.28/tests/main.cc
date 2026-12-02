#include <json5_parser.h>

#include <cstdio>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

static int failures = 0;

#define CHECK(cond)                                                           \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__,   \
                   #cond);                                                    \
      ++failures;                                                             \
    }                                                                         \
  } while (0)

int main() {
  using namespace json5_parser;

  const std::string doc =
      "{ // a comment\n"
      "  \"a\": 0xfe,\n"
      "  \"b\": [1, 2, 3,],\n"
      "  \"c\": +Infinity,\n"
      "  \"d\": \"x/*y*/\"\n"
      "}";
  mValue v;
  CHECK(read(doc, v));
  CHECK(v.type() == obj_type);
  const mObject& obj = v.get_obj();
  CHECK(obj.size() == 4);
  CHECK(obj.at("a").get_int() == 254);
  const mArray& b = obj.at("b").get_array();
  CHECK(b.size() == 3);
  CHECK(b[0].get_int() == 1 && b[1].get_int() == 2 && b[2].get_int() == 3);
  CHECK(obj.at("c").get_real() == std::numeric_limits<double>::infinity());
  CHECK(obj.at("d").get_str() == "x/*y*/");

  // The Value type and the stream overload.
  Value cv;
  std::istringstream in("[true, null, -1.5]");
  CHECK(read(in, cv));
  CHECK(cv.get_array().size() == 3);
  CHECK(cv.get_array()[0].get_bool());
  CHECK(cv.get_array()[1].is_null());
  CHECK(cv.get_array()[2].get_real() == -1.5);

  mValue bad;
  CHECK(!read("[1 2 3]", bad));
  bool threw = false;
  try {
    read_or_throw("[1 2 3]", bad);
  } catch (const Error_position& e) {
    threw = e.line_ == 1;
  }
  CHECK(threw);

  CHECK(write(mValue(42)) == "42");
  CHECK(write(mValue(std::string("s"))) == "\"s\"");
  mObject k;
  k["k"] = std::string("v");
  CHECK(write(mValue(k)) == "{\"k\":\"v\"}");
  mArray arr;
  arr.push_back(std::string("value_1"));
  arr.push_back(1);
  CHECK(write(mValue(arr)) == "[\"value_1\",1]");

  if (failures == 0) std::puts("ok");
  return failures == 0 ? 0 : 1;
}
