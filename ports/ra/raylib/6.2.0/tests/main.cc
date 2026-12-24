#include <raylib.h>
#include <raymath.h>

// Upstream's examples choose their shaders by these.
#if !defined(PLATFORM_DESKTOP) || !defined(GRAPHICS_API_OPENGL_33)
#error "upstream's public macros are missing"
#endif

#include <cstdlib>
#include <iostream>
#include <string>

int main() {
  SetTraceLogLevel(LOG_WARNING);

  // The operators that raymath.h has for C++.
  const Vector2 sum = Vector2{1, 2} + Vector2{3, 4} * 2.0f;
  const Rectangle bounds = {0, 0, 8, 11};
  const bool inside = CheckCollisionPointRec(sum, bounds);

  Image image = GenImageGradientLinear(1, 256, 0, BLACK, WHITE);
  const Color top = GetImageColor(image, 0, 0);
  const Color bottom = GetImageColor(image, 0, 255);
  UnloadImage(image);

  int count = 0;
  int *codepoints = LoadCodepoints("a\xc3\xa9\xe2\x82\xac", &count);
  const bool text = count == 3 && codepoints[2] == 0x20ac;
  UnloadCodepoints(codepoints);

  if (sum != Vector2{7, 10} || !inside || top.r > 1 || bottom.r < 254 ||
      !text || IsWindowReady()) {
    std::cerr << sum.x << ' ' << sum.y << ' ' << inside << ' ' << int(top.r)
              << ' ' << int(bottom.r) << ' ' << count << '\n';
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
