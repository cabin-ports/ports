#include <MyGUI.h>
#include <MyGUI_DummyPlatform.h>
#include <MyGUI_ResourceTrueTypeFont.h>
#include <MyGUI_UString.h>
#include <MyGUI_XmlDocument.h>

#include <sstream>
#include <utility>
#include <vector>

int main() {
  MyGUI::DummyPlatform platform;
  platform.initialise("");
  platform.getRenderManagerPtr()->setViewSize(640, 480);
  MyGUI::Gui gui;
  gui.initialise("");
  MyGUI::LayerManager::getInstance().createLayerAt("Main", "OverlappedLayer", 0);
  auto* window = gui.createWidget<MyGUI::Window>(
      "Default", 20, 30, 200, 120, MyGUI::Align::Default, "Main");

  window->setSnap(false);
  window->setMinSize(80, 60);
  window->setMaxSize(260, 180);
  window->setCoord(MyGUI::IntCoord::parse("196 126 24 24"));
  const bool anchored = window->getCoord() == MyGUI::IntCoord(140, 90, 80, 60);
  window->setCoord(140, 90, 300, 240);
  const bool capped = window->getCoord() == MyGUI::IntCoord(140, 90, 260, 180);

  window->setSnap(true);
  window->setCoord(480, 360, 156, 114);
  const bool snapped = window->getCoord() == MyGUI::IntCoord(480, 360, 160, 120);
  gui.shutdown();
  platform.shutdown();

  MyGUI::ResourceTrueTypeFont font;
  font.addCodePointRange('A', 'Z');
  font.removeCodePointRange('I', 'R');
  const std::vector<std::pair<MyGUI::Char, MyGUI::Char>> expected{
      {'A', 'H'}, {'S', 'Z'}};
  const bool split = font.getCodePointRanges() == expected;

  constexpr char utf8[] = "caf\xc3\xa9";
  MyGUI::UString text;
  text.assign(utf8);
  const bool roundtrip = text.length() == 4 && text.asUTF8() == utf8;

  std::istringstream xml("<Widget name='Main'/>");
  MyGUI::xml::Document document;
  auto root = document.open(xml) ? document.getRoot() : nullptr;
  const bool parsed = root != nullptr && root->getName() == "Widget" &&
                      root->findAttribute("name") == "Main";
  return anchored && capped && snapped && split && roundtrip && parsed ? 0 : 1;
}
