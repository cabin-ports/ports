#define GUILITE_ON
#include "GuiLite.h"

#include <cstdio>

static int failures;

#define CHECK_EQ(actual, expected)                                          \
  do {                                                                      \
    unsigned int a_ = (actual), e_ = (expected);                            \
    if (a_ != e_) {                                                         \
      std::fprintf(stderr, "%s:%d: %s = 0x%08x, expected 0x%08x\n",         \
                   __FILE__, __LINE__, #actual, a_, e_);                    \
      ++failures;                                                           \
    }                                                                       \
  } while (0)

int main() {
  const unsigned int red = GL_RGB(255, 0, 0);
  const unsigned int green = GL_RGB(0, 255, 0);
  const unsigned int blue = GL_RGB(0, 0, 255);

  // An 8x8 32-bit framebuffer owned by the test; the display draws into it.
  unsigned int fb[8 * 8] = {};
  c_display display(fb, 8, 8, 8, 8, 4, 1);
  c_surface* surface = display.alloc_surface(Z_ORDER_LEVEL_0);
  surface->set_active(true);

  surface->fill_rect(2, 2, 5, 4, red, Z_ORDER_LEVEL_0);
  surface->draw_pixel(7, 7, blue, Z_ORDER_LEVEL_0);
  surface->draw_pixel(0, 0, green, Z_ORDER_LEVEL_0);
  surface->draw_pixel(8, 0, green, Z_ORDER_LEVEL_0);  // outside: ignored
  surface->draw_pixel(0, -1, green, Z_ORDER_LEVEL_0);

  for (int y = 0; y < 8; ++y) {
    for (int x = 0; x < 8; ++x) {
      unsigned int expected = 0;
      if (x >= 2 && x <= 5 && y >= 2 && y <= 4) expected = red;
      if (x == 7 && y == 7) expected = blue;
      if (x == 0 && y == 0) expected = green;
      CHECK_EQ(fb[y * 8 + x], expected);
      CHECK_EQ(surface->get_pixel(x, y, Z_ORDER_LEVEL_0), expected);
    }
  }

  // A fill clipped to the surface leaves no write past its last row.
  surface->fill_rect(-3, 6, 20, 20, green, Z_ORDER_LEVEL_0);
  CHECK_EQ(fb[6 * 8 + 0], green);
  CHECK_EQ(fb[7 * 8 + 7], green);
  CHECK_EQ(fb[5 * 8 + 7], 0u);

  // RGB565 conversion drops the low bits and the alpha byte.
  CHECK_EQ(GL_RGB_32_to_16(red), 0xF800u);
  CHECK_EQ(GL_RGB_32_to_16(green), 0x07E0u);
  CHECK_EQ(GL_RGB_32_to_16(blue), 0x001Fu);
  CHECK_EQ(GL_RGB_16_to_32(0xF800), 0xFFF80000u);
  CHECK_EQ(GL_RGB_16_to_32(0x07E0), 0xFF00FC00u);
  CHECK_EQ(GL_RGB_16_to_32(0x001F), 0xFF0000F8u);

  // A 16-bit display stores RGB565 and get_pixel expands it back.
  unsigned short fb16[4 * 4] = {};
  c_display display16(fb16, 4, 4, 4, 4, 2, 1);
  c_surface* surface16 = display16.alloc_surface(Z_ORDER_LEVEL_0);
  surface16->set_active(true);
  surface16->draw_pixel(1, 2, red, Z_ORDER_LEVEL_0);
  CHECK_EQ(fb16[2 * 4 + 1], 0xF800u);
  CHECK_EQ(surface16->get_pixel(1, 2, Z_ORDER_LEVEL_0), 0xFFF80000u);

  if (failures) return 1;
  std::puts("guilite ok");
  return 0;
}
