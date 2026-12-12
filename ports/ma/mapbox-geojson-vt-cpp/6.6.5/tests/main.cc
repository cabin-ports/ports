// Tiles a small FeatureCollection and checks tile coordinates against the
// Web Mercator projection computed here, independently of the library.
#include <mapbox/geojsonvt.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>

namespace {

namespace geo = mapbox::geometry;
namespace vt = mapbox::geojsonvt;
using mapbox::feature::feature;
using mapbox::feature::feature_collection;
using i16 = std::int16_t;

bool ok = true;

void check(bool pass, const char* what) {
  if (!pass) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ok = false;
  }
}

const double kPi = 3.14159265358979323846;

// Tile y at z0 (extent 4096) of a latitude.
int mercator_y(double lat) {
  const double phi = lat * kPi / 180;
  return static_cast<int>(std::lround((0.5 - std::log(std::tan(kPi / 4 + phi / 2)) / (2 * kPi)) * 4096));
}

template <class G>
feature<double> make(G g, const char* name) {
  feature<double> f{std::move(g)};
  f.properties["name"] = std::string(name);
  return f;
}

const feature<i16>& find_feature(const vt::Tile& tile, const char* name) {
  for (const auto& f : tile.features)
    if (f.properties.at("name").get<std::string>() == name)
      return f;
  std::fprintf(stderr, "FAIL: no feature %s\n", name);
  std::exit(1);
}

const geo::line_string<i16>& find_line(const vt::Tile& tile) {
  return find_feature(tile, "line").geometry.get<geo::line_string<i16>>();
}

}  // namespace

int main() {
  feature_collection<double> fc;
  fc.push_back(make(geo::point<double>(-90, 0), "w"));
  fc.push_back(make(geo::point<double>(0, 45), "n"));
  fc.push_back(make(geo::line_string<double>{{-90, 0}, {90, 0}}, "line"));
  fc.push_back(make(geo::polygon<double>{{{-90, -45}, {90, -45}, {90, 45}, {-90, 45}, {-90, -45}}}, "box"));

  vt::Options opts;
  opts.generateId = true;
  opts.lineMetrics = true;
  vt::GeoJSONVT index(fc, opts);

  // z0: one tile holding every feature, in extent units.
  const auto& t0 = index.getTile(0, 0, 0).features;
  check(t0.size() == 4, "z0 feature count");
  if (t0.size() == 4) {
    const auto& w = t0[0].geometry.get<geo::point<i16>>();
    check(w.x == 1024 && w.y == 2048, "z0 point at (-90,0)");
    check(t0[0].properties.at("name").get<std::string>() == "w", "properties kept");
    check(t0[0].id.get<std::uint64_t>() == 0 && t0[3].id.get<std::uint64_t>() == 3, "generated ids");

    const auto& n = t0[1].geometry.get<geo::point<i16>>();
    check(n.x == 2048 && std::abs(n.y - mercator_y(45)) <= 1, "z0 point at (0,45)");

    const auto& l = t0[2].geometry.get<geo::line_string<i16>>();
    check(l.size() == 2 && l[0].x == 1024 && l[1].x == 3072 && l[0].y == 2048 && l[1].y == 2048, "z0 line");

    const auto& poly = t0[3].geometry.get<geo::polygon<i16>>();
    check(poly.size() == 1 && poly[0].size() == 5, "z0 polygon ring");
    if (poly.size() == 1 && poly[0].size() == 5) {
      i16 minx = 32767, maxx = 0, miny = 32767, maxy = 0;
      for (const auto& q : poly[0]) {
        minx = std::min(minx, q.x);
        maxx = std::max(maxx, q.x);
        miny = std::min(miny, q.y);
        maxy = std::max(maxy, q.y);
      }
      check(minx == 1024 && maxx == 3072, "z0 polygon x extent");
      check(std::abs(miny - mercator_y(45)) <= 1 && std::abs(maxy - mercator_y(-45)) <= 1, "z0 polygon y extent");
    }
  }

  // z1: the line crosses the tile boundary and is clipped to each tile plus
  // a 64-unit buffer; lineMetrics records the clipped fraction of the line.
  const auto& ll = find_line(index.getTile(1, 0, 0));
  const auto& rl = find_line(index.getTile(1, 1, 0));
  check(ll.size() == 2 && ll[0].x == 2048 && ll[1].x == 4160 && ll[0].y == 4096, "z1 left line clipped");
  check(rl.size() == 2 && rl[0].x == -64 && rl[1].x == 2048 && rl[0].y == 4096, "z1 right line clipped");
  const auto& lm = find_feature(index.getTile(1, 0, 0), "line").properties;
  check(lm.count("mapbox_clip_start") == 1 && lm.count("mapbox_clip_end") == 1, "line metrics present");
  if (lm.count("mapbox_clip_start") == 1 && lm.count("mapbox_clip_end") == 1) {
    check(lm.at("mapbox_clip_start").get<double>() == 0, "line metrics start");
    check(lm.at("mapbox_clip_end").get<double>() == 0.515625, "line metrics end");
  }

  bool threw = false;
  try {
    index.getTile(19, 0, 0);
  } catch (const std::runtime_error&) {
    threw = true;
  }
  check(threw, "zoom above maxZoom throws");

  return ok ? 0 : 1;
}
