#include <tinyxml2.h>

#include <cstdio>
#include <cstring>

#define CHECK(cond)                                                  \
  do {                                                               \
    if (!(cond)) {                                                   \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                      \
    }                                                                \
  } while (0)

using namespace tinyxml2;

int main() {
  XMLDocument doc;
  CHECK(doc.Parse("<root id=\"7\"><item n=\"1\">a &amp; b</item><item n=\"2\">3.5</item></root>") ==
        XML_SUCCESS);
  XMLElement* root = doc.RootElement();
  CHECK(root && std::strcmp(root->Name(), "root") == 0);
  CHECK(root->IntAttribute("id") == 7);

  XMLElement* first = root->FirstChildElement("item");
  CHECK(first && first->IntAttribute("n") == 1);
  CHECK(std::strcmp(first->GetText(), "a & b") == 0);
  XMLElement* second = first->NextSiblingElement("item");
  CHECK(second && second->DoubleText() == 3.5);
  CHECK(second->NextSiblingElement("item") == nullptr);

  // Mutate, then serialise compactly.
  root->SetAttribute("id", 8);
  XMLPrinter printer(nullptr, true);
  doc.Print(&printer);
  CHECK(std::strcmp(printer.CStr(),
                    "<root id=\"8\"><item n=\"1\">a &amp; b</item><item n=\"2\">3.5</item></root>") == 0);

  XMLDocument bad;
  CHECK(bad.Parse("<a><b></a>") == XML_ERROR_MISMATCHED_ELEMENT);
  CHECK(bad.Error());
  return 0;
}
