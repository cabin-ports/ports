#include <nlohmann/json.hpp>

#include <string>

int main() {
  using nlohmann::json;
  const json j = json::parse(R"({"name":"cabin","ports":[1,2,3],"nested":{"ok":true,"pi":1.5}})");
  if (j["name"].get<std::string>() != "cabin") return 1;
  if (j["ports"].size() != 3 || j["ports"][2].get<int>() != 3) return 2;
  if (!j["nested"]["ok"].get<bool>() || j["nested"]["pi"].get<double>() != 1.5) return 3;

  json o = json::object();
  o["b"] = 1;
  o["a"] = {1, 2};
  if (o.dump() != R"({"a":[1,2],"b":1})") return 4;
  if (json::parse(j.dump()) != j) return 5;
  if (o.dump(2) != "{\n  \"a\": [\n    1,\n    2\n  ],\n  \"b\": 1\n}") return 6;

  try {
    (void)json::parse("{\"a\": }");
    return 7;
  } catch (const json::parse_error&) {
  }
  return 0;
}
