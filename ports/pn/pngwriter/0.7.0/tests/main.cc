#include <pngwriter.h>

#include <cstdio>
#include <fstream>

#if !defined(USE_FREETYPE) || defined(NO_FREETYPE)
#error "PNGwriter must expose FreeType by default"
#endif

int main() {
  const char* path = "roundtrip.png";
  pngwriter image(3, 2, 0, path);
  image.plot(2, 1, 0x1234, 0x5678, 0x9abc);
  image.close();

  pngwriter decoded;
  decoded.readfromfile(path);
  if (std::remove(path) != 0 || decoded.getwidth() != 3 ||
      decoded.getheight() != 2 || decoded.getbitdepth() != 16 ||
      decoded.read(2, 1, 1) != 0x1234 || decoded.read(2, 1, 2) != 0x5678 ||
      decoded.read(2, 1, 3) != 0x9abc || decoded.read(2, 2) != 0)
    return 1;

  // A one-glyph test font with a four-pixel advance at PNGwriter's 100 dpi.
  char font_path[] = "advance.bdf";
  std::ofstream font(font_path, std::ios::binary);
  font << R"(STARTFONT 2.1
FONT advance
SIZE 18 100 100
FONTBOUNDINGBOX 1 1 0 0
CHARS 1
STARTCHAR A
ENCODING 65
SWIDTH 160 0
DWIDTH 4 0
BBX 1 1 0 0
BITMAP
80
ENDCHAR
ENDFONT
)";
  font.close();
  if (!font) return 2;
  char text[] = "AA";
  const int width = pngwriter::get_text_width(font_path, 18, text);
  if (std::remove(font_path) != 0 || width != 8) return 3;
  return 0;
}
