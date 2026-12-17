#include <osmanip/manipulators/colsty.hpp>
#include <osmanip/manipulators/common.hpp>
#include <osmanip/manipulators/cursor.hpp>
#include <sstream>

int main() {
  std::ostringstream out;
  out << osm::feat(osm::crs, "right", 12) << osm::RGB(7, 42, 255) << "ok"
      << osm::feat(osm::rst, "all");
  return out.str() == "\x1b[12C\x1b[38;2;7;42;255mok\x1b[0m" ? 0 : 1;
}
