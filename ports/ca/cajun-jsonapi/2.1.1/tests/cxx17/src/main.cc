#include "cajun/json/elements.h"
#include "cajun/json/reader.h"
#include "cajun/json/writer.h"

#include <cstdio>
#include <sstream>

int main() {
  std::istringstream in("{\"a\":1,\"b\":[true,null],\"c\":\"x\"}");
  json::Object object;
  json::Reader::Read(object, in);

  // Each looks a member up by its name.
  object["a"] = json::Number(2);
  object.Erase(object.Find("b"));
  const json::Object& constant = object;
  const json::Number& a = constant["a"];

  std::ostringstream out;
  json::Writer::Write(object, out);
  if (a.Value() != 2 || object.Size() != 2 || object.Find("b") != object.End()) {
    std::fprintf(stderr, "wrong members: %s\n", out.str().c_str());
    return 1;
  }
  std::puts("cajun-jsonapi c++17 ok");
  return 0;
}
