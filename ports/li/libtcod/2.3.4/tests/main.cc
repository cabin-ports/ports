#include <libtcod.hpp>

#include <array>
#include <cstdio>
#include <exception>
#include <optional>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "CHECK(%s)\n", what);
    ++failures;
  }
}

int main() {
  // UTF-8 printing through the C++ API (decoded by utf8proc).
  auto console = tcod::Console{6, 1};
  tcod::print(console, {0, 0}, "h\xC3\xA9llo", std::nullopt, std::nullopt);
  check(console.at({0, 0}).ch == 'h', "h");
  check(console.at({1, 0}).ch == 0xE9, "e-acute");
  check(console.at({4, 0}).ch == 'o', "o");
  bool threw = false;
  try {
    tcod::print(console, {0, 0}, "\xC3", std::nullopt, std::nullopt);
  } catch (const std::exception&) {
    threw = true;
  }
  check(threw, "malformed UTF-8 throws");

  // Field of view on a 5x5 open map with one wall at (3,2).
  TCODMap map{5, 5};
  map.clear(true, true);
  map.setProperties(3, 2, false, false);
  map.computeFov(2, 2, 0, true, FOV_SYMMETRIC_SHADOWCAST);
  check(map.isInFov(3, 2), "lit wall");
  check(!map.isInFov(4, 2), "shadow");
  check(map.isInFov(4, 3), "beside the shadow");

  // Heightmap normalization.
  TCODHeightMap heightmap{3, 3};
  heightmap.setValue(1, 1, 4.0f);
  heightmap.setValue(0, 0, 2.0f);
  heightmap.normalize(0.0f, 1.0f);
  check(heightmap.getValue(1, 1) == 1.0f, "max");
  check(heightmap.getValue(0, 0) == 0.5f, "middle");
  check(heightmap.getValue(2, 2) == 0.0f, "min");

  // A Bresenham line.
  std::vector<std::array<int, 2>> points;
  for (auto&& point : tcod::BresenhamLine({0, 0}, {3, 1})) points.push_back(point);
  const std::vector<std::array<int, 2>> expected{{{0, 0}}, {{1, 0}}, {{2, 1}}, {{3, 1}}};
  check(points == expected, "line");

  if (failures) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("libtcod %s: ok\n", TCOD_STRVERSION);
  return 0;
}
