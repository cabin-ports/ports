#include <pngwriter.h>

#include <iostream>
#include <sstream>
#include <string>

#if !defined(NO_FREETYPE) || defined(USE_FREETYPE)
#error "The no-freetype target must expose NO_FREETYPE"
#endif

int main() {
  pngwriter image(3, 2, 0, "unused.png");
  image.line(1, 1, 3, 1, 65535, 0, 0);
  if (image.read(2, 1, 1) != 65535 || image.read(2, 2, 1) != 0) return 1;

  char font[] = "unused.bdf";
  char text[] = "A";
  std::ostringstream errors;
  std::streambuf* saved = std::cerr.rdbuf(errors.rdbuf());
  const int width = pngwriter::get_text_width(font, 18, text);
  std::cerr.rdbuf(saved);
  if (width != 0 ||
      errors.str().find("without Freetype support") == std::string::npos)
    return 2;
  return 0;
}
