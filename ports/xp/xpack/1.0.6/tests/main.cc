#include <xpack/json.h>
#include <xpack/xml.h>

#include <stdexcept>
#include <string>
#include <vector>

struct Item {
  int id;
  std::string name;
  std::vector<int> tags;
  XPACK(O(id, name, tags));
};

int main() {
  const Item item{12345, "A&B", {1, 2}};

  const std::string json = xpack::json::encode(item);
  if (json != R"({"id":12345,"name":"A&B","tags":[1,2]})") return 1;

  Item from_json{};
  xpack::json::decode(json, from_json);
  if (from_json.id != item.id || from_json.name != item.name ||
      from_json.tags != item.tags) return 2;

  const std::string xml = xpack::xml::encode(item, "item");
  if (xml != "<item><id>12345</id><name>A&amp;B</name>"
             "<tags><tags>1</tags><tags>2</tags></tags></item>") return 3;

  Item from_xml{};
  xpack::xml::decode(xml, from_xml);
  if (from_xml.id != item.id || from_xml.name != item.name ||
      from_xml.tags != item.tags) return 4;

  try {
    xpack::json::decode("{", from_json);
    return 5;
  } catch (const std::runtime_error&) {
  }
  try {
    xpack::xml::decode("<item>", from_xml);
    return 6;
  } catch (const std::runtime_error&) {
  }
}
