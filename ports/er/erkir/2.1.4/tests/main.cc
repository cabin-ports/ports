// Upstream's own vectors (test/test.cpp) and tolerances.
#include <cmath>
#include <cstdio>
#include <string>

#include "ellipsoidalpoint.h"
#include "sphericalpoint.h"

using namespace erkir;

static int failed = 0;

static void near(const char *what, double actual, double expected) {
  if (!(std::abs(actual - expected) <= 0.001)) {  // also rejects NaN
    std::fprintf(stderr, "%s: got %.6f, expected %.6f\n", what, actual, expected);
    ++failed;
  }
}

static void same(const char *what, const Point &actual, const Point &expected) {
  if (actual != expected) {  // within 1e-4 degrees
    std::fprintf(stderr, "%s: got (%.6f, %.6f)\n", what, actual.latitude().degrees(),
                 actual.longitude().degrees());
    ++failed;
  }
}

int main() {
  spherical::Point p1{52.205, 0.119}, p2{48.857, 2.351};
  near("distance", p1.distanceTo(p2), 404279.164);
  near("bearing", p1.bearingTo(p2), 156.167);
  near("final bearing", p1.finalBearingTo(p2), 157.890);
  same("midpoint", p1.midpointTo(p2), {50.5363, 1.2746});
  same("destination", spherical::Point{51.4778, -0.0015}.destinationPoint(7794.0, 300.7),
       {51.5135, -0.0983});

  // The rhumbMidpointTo case 2.1.4 fixes (upstream issue 12).
  same("rhumb midpoint",
       spherical::Point{57.124907085007038, 11.000396816127818}.rhumbMidpointTo(
           {57.124907085007429, 11.166426363946812}),
       {57.124907085007234, 11.083411590037315});

  near("vincenty distance",
       ellipsoidal::Point(50.06632, -5.71475).distanceTo(ellipsoidal::Point(58.64402, -3.07009)),
       969954.169);
  same("vincenty destination",
       ellipsoidal::Point(-37.95103, 144.42487).destinationPoint(54972.271, 306.86816),
       {-37.6528, 143.9265});

  // Plain and Unicode (degree, right single and double quotation mark) spellings.
  const char *const inputs[] = {"45 46 47.36 S", "45\xC2\xB0" "46\xE2\x80\x99" "47.36\xE2\x80\x9D S"};
  for (const char *in : inputs) {
    const std::string dms = Latitude::fromString(in).toString(Coordinate::Format::DMS);
    if (dms != "45\xC2\xB0 46' 47.36\" S") {
      std::fprintf(stderr, "dms of %s: got %s\n", in, dms.c_str());
      ++failed;
    }
  }
  return failed ? 1 : 0;
}
