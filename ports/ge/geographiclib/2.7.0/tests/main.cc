#include <GeographicLib/Constants.hpp>
#include <GeographicLib/Geodesic.hpp>
#include <GeographicLib/Math.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

// upstream's checkEquals (tests/geodtest.cpp:20-25)
void near(double got, double want, double tol, const char* what) {
  if (!(std::fabs(got - want) <= tol)) {
    std::printf("FAIL: %s = %.17g, want %.17g +/- %g\n", what, got, want, tol);
    ++failures;
  }
}

}  // namespace

int main() {
  using GeographicLib::Geodesic;

  // Config.h as patch 0001 fills it in.
  check(GEOGRAPHICLIB_VERSION_MAJOR == 2 && GEOGRAPHICLIB_VERSION_MINOR == 7 &&
            GEOGRAPHICLIB_VERSION_PATCH == 0,
        "version macros");
  check(GEOGRAPHICLIB_VERSION == GEOGRAPHICLIB_VERSION_NUM(2, 7, 0),
        "GEOGRAPHICLIB_VERSION");
  check(std::strcmp(GEOGRAPHICLIB_VERSION_STRING, "2.7") == 0,
        "GEOGRAPHICLIB_VERSION_STRING");
#if defined(_WIN32)
  check(std::strcmp(GEOGRAPHICLIB_DATA, "C:/ProgramData/GeographicLib") == 0,
        "GEOGRAPHICLIB_DATA");
#else
  check(std::strcmp(GEOGRAPHICLIB_DATA, "/usr/local/share/GeographicLib") == 0,
        "GEOGRAPHICLIB_DATA");
#endif
  check(GEOGRAPHICLIB_PRECISION == 2 && GEOGRAPHICLIB_SHARED_LIB == 0,
        "precision and library type");
  // What CMake's check_type_size and test_big_endian would measure.
  check((GEOGRAPHICLIB_HAVE_LONG_DOUBLE != 0) ==
            (sizeof(long double) > sizeof(double)),
        "GEOGRAPHICLIB_HAVE_LONG_DOUBLE");
  const unsigned int one = 1;
  unsigned char low;
  std::memcpy(&low, &one, 1);
  check(GeographicLib::Math::bigendian == (low == 0), "Math::bigendian");

  check(GeographicLib::Constants::WGS84_a() == 6378137, "WGS84_a");

  // The first case of upstream's tests/geodtest.cpp:29-32, with the
  // tolerances of its testinverse and testdirect (:124-131, :152-160).
  const Geodesic& g = Geodesic::WGS84();
  double s12, azi1, azi2, m12, M12, M21, S12;
  double a12 = g.Inverse(35.60777, -139.44815, -11.17491, -69.95921, s12,
                         azi1, azi2, m12, M12, M21, S12);
  near(azi1, 111.098748429560326, 1e-13, "Inverse azi1");
  near(azi2, 129.289270889708762, 1e-13, "Inverse azi2");
  near(s12, 8935244.5604818305, 1e-8, "Inverse s12");
  near(a12, 80.50729714281974, 1e-13, "Inverse a12");
  near(m12, 6273170.2055303837, 1e-8, "Inverse m12");
  near(M12, 0.16606318447386067, 1e-15, "Inverse M12");
  near(M21, 0.16479116945612937, 1e-15, "Inverse M21");
  near(S12, 12841384694976.432, 0.1, "Inverse S12");

  double lat2, lon2;
  a12 = g.Direct(35.60777, -139.44815, 111.098748429560326,
                 8935244.5604818305, lat2, lon2, azi2, m12, M12, M21, S12);
  near(lat2, -11.17491, 1e-13, "Direct lat2");
  near(lon2, -69.95921, 1e-13, "Direct lon2");
  near(azi2, 129.289270889708762, 1e-13, "Direct azi2");
  near(a12, 80.50729714281974, 1e-13, "Direct a12");
  near(m12, 6273170.2055303837, 1e-8, "Direct m12");
  near(M12, 0.16606318447386067, 1e-15, "Direct M12");
  near(M21, 0.16479116945612937, 1e-15, "Direct M21");
  near(S12, 12841384694976.432, 0.1, "Direct S12");

  return failures == 0 ? 0 : 1;
}
