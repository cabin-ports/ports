#include <units/units.hpp>

#include <cmath>
#include <string>

static bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

int main() {
  if (units::to_string(units::m) != "m") return 1;
  if (units::to_string(units::m.inv()) != "1/m") return 2;
  if (!near(units::convert(1.0, units::precise::ft, units::precise::in), 12.0)) return 3;
  if (!near(units::convert(1.0, units::precise::mile, units::precise::km), 1.609344)) return 4;
  if (!near(units::convert(100.0, units::precise::degC, units::precise::K), 373.15)) return 5;

  const units::precise_unit km = units::unit_from_string("km");
  if (!near(units::convert(2.0, km, units::precise::m), 2000.0)) return 6;
  if (!units::is_error(units::unit_from_string("bob and harry"))) return 7;

  const units::precise_measurement pm = units::measurement_from_string("23.7 m/s");
  if (pm != 23.7 * units::precise::m / units::precise::s) return 8;
  const units::measurement area = (45.0 * units::m) * (20.0 * units::m);
  if (!near(area.value(), 900.0) || area.units() != units::m * units::m) return 9;

  if (units::getCommodityName(units::getCommodity("water")) != "water") return 10;
  return 0;
}
