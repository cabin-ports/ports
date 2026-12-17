#include <openddlparser/OpenDDLParser.h>

int main() {
  const char input[] = "Count $apples { int32 { 42 } }";
  ODDLParser::OpenDDLParser parser(input, sizeof(input) - 1);
  if (!parser.parse()) return 1;

  const auto *root = parser.getRoot();
  if (!root) return 2;
  const auto &children = root->getChildNodeList();
  if (children.size() != 1 || !children.front()) return 3;

  const auto *node = children.front();
  if (node->getType() != "Count" || node->getName() != "apples") return 4;

  auto *value = node->getValue();
  if (!value || value->m_type != ODDLParser::Value::ValueType::ddl_int32 ||
      value->getInt32() != 42)
    return 5;
  return 0;
}
