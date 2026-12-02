#include <cstdio>
#include <string>
#include <vector>

#include <ftxui/component/component.hpp>
#include <ftxui/component/component_options.hpp>
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <ftxui/screen/screen.hpp>
#include <ftxui/screen/string.hpp>

static int failures;

#define EXPECT(cond)                                                 \
  do {                                                               \
    if (!(cond)) {                                                   \
      std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond);   \
      ++failures;                                                    \
    }                                                                \
  } while (0)

int main() {
  using namespace ftxui;

  // dom + screen: a bordered text rendered into a 5x3 screen.
  Screen screen(5, 3);
  Render(screen, text("text") | border);
  EXPECT(screen.ToString() ==
         "\xe2\x95\xad\xe2\x94\x80\xe2\x94\x80\xe2\x94\x80\xe2\x95\xae\r\n"
         "\xe2\x94\x82tex\xe2\x94\x82\r\n"
         "\xe2\x95\xb0\xe2\x94\x80\xe2\x94\x80\xe2\x94\x80\xe2\x95\xaf");

  // screen: CJK glyphs are two cells wide, control characters none.
  EXPECT(string_width("a") == 1);
  EXPECT(string_width("\xe6\xb5\x8b\xe8\xaf\x95") == 4);  // U+6D4B U+8BD5
  EXPECT(string_width("\x01") == 0);
  EXPECT(string_width("a\x01" "a") == 2);
  const std::vector<std::string> glyphs =
      Utf8ToGlyphs("\xe6\xb5\x8b\xe8\xaf\x95");
  EXPECT(glyphs.size() == 4 && glyphs[0] == "\xe6\xb5\x8b" && glyphs[1].empty());

  // component: an Input takes typed characters.
  std::string content;
  Component input = Input(&content, InputOption{});
  EXPECT(input->OnEvent(Event::Character('a')));
  EXPECT(input->OnEvent(Event::Character('b')));
  EXPECT(input->OnEvent(Event::Character('c')));
  EXPECT(content == "abc");

  return failures == 0 ? 0 : 1;
}
