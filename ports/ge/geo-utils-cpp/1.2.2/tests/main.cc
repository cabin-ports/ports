#include <geo/geo.hpp>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,      \
                   __LINE__, #cond);                                   \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

int main() {
  const std::vector<geo::LatLng> path = {
      {38.5, -120.2}, {40.7, -120.95}, {43.252, -126.453}};
  const std::string encoded = geo::encode(path);
  CHECK(encoded == "_p~iF~ps|U_ulLnnqC_mqNvxq`@");

  const auto decoded = geo::decode(encoded);
  CHECK(decoded.size() == path.size());
  for (std::size_t i = 0; i < decoded.size() && i < path.size(); ++i) {
    CHECK(std::abs(decoded[i].lat - path[i].lat) < 1e-5);
    CHECK(std::abs(decoded[i].lng - path[i].lng) < 1e-5);
  }

  CHECK(geo::encode(std::vector<geo::LatLng>{{0.0, 0.0}}) == "??");

  // A quarter of a meridian on the spherical Earth: pi/2 * radius.
  const double quarter =
      geo::distance_between({0.0, 0.0}, {90.0, 0.0});
  CHECK(std::abs(quarter - 6371009.0 * std::acos(-1.0) / 2.0) < 1e-6 * quarter);

  const std::vector<geo::LatLng> square = {
      {0.0, 0.0}, {0.0, 10.0}, {10.0, 10.0}, {10.0, 0.0}};
  CHECK(geo::contains({5.0, 5.0}, square));
  CHECK(!geo::contains({15.0, 5.0}, square));

  CHECK(GEO_UTILS_CPP_VERSION == 10202);

  return failures == 0 ? 0 : 1;
}
