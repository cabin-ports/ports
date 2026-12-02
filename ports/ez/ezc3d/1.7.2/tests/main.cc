#include <ezc3d/ezc3d_all.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << __FILE__ << ":" << __LINE__ << ": " << #cond << "\n";       \
      ++failures;                                                              \
    }                                                                          \
  } while (0)

int main() {
  using namespace ezc3d;

  c3d out;
  ParametersNS::GroupNS::Parameter pointRate("RATE");
  pointRate.set(std::vector<double>{100}, {1});
  out.parameter("POINT", pointRate);
  ParametersNS::GroupNS::Parameter analogRate("RATE");
  analogRate.set(std::vector<double>{1000}, {1});
  out.parameter("ANALOG", analogRate);
  out.point("p1");
  out.point("p2");
  out.analog("a1");
  out.analog("a2");

  CHECK(out.header().nb3dPoints() == 2);
  CHECK(out.header().nbAnalogs() == 2);
  CHECK(out.header().nbAnalogByFrame() == 10);

  // Frame f holds points (f+1)*(1, 2, 3) and, in subframe s, channel c = 10*f
  // + s + 100*c.
  for (size_t f = 0; f < 2; ++f) {
    DataNS::Points3dNS::Points points;
    for (size_t p = 0; p < 2; ++p) {
      DataNS::Points3dNS::Point point;
      point.x(static_cast<double>(f + 1));
      point.y(static_cast<double>(2 * (f + 1)));
      point.z(static_cast<double>(3 * (f + 1)));
      points.point(point);
    }
    DataNS::AnalogsNS::Analogs analogs;
    for (size_t s = 0; s < 10; ++s) {
      DataNS::AnalogsNS::SubFrame subframe;
      for (size_t c = 0; c < 2; ++c) {
        DataNS::AnalogsNS::Channel channel;
        channel.data(static_cast<double>(10 * f + s + 100 * c));
        subframe.channel(channel);
      }
      analogs.subframe(subframe);
    }
    DataNS::Frame frame;
    frame.add(points, analogs);
    out.frame(frame);
  }

#ifdef _WIN32
  const char *tmp = std::getenv("TEMP");
#else
  const char *tmp = std::getenv("TMPDIR");
#endif
  const std::string path =
      std::string(tmp && *tmp ? tmp : ".") + "/ezc3d-consumer-test.c3d";
  out.write(path);
  c3d in(path);
  std::remove(path.c_str());

  CHECK(in.header().nbFrames() == 2);
  CHECK(in.header().frameRate() == 100.0f);
  CHECK(in.header().nb3dPoints() == 2);
  CHECK(in.header().nbAnalogs() == 2);
  CHECK(in.header().nbAnalogByFrame() == 10);
  CHECK(in.parameters().group("ANALOG").parameter("RATE").valuesAsDouble()[0] ==
        1000.0);
  const std::vector<std::string> pointLabels =
      in.parameters().group("POINT").parameter("LABELS").valuesAsString();
  CHECK(pointLabels.size() == 2 && pointLabels[0] == "p1" &&
        pointLabels[1] == "p2");
  const std::vector<std::string> analogLabels =
      in.parameters().group("ANALOG").parameter("LABELS").valuesAsString();
  CHECK(analogLabels.size() == 2 && analogLabels[0] == "a1" &&
        analogLabels[1] == "a2");

  const DataNS::Points3dNS::Point &p = in.data().frame(1).points().point(1);
  CHECK(p.x() == 2.0 && p.y() == 4.0 && p.z() == 6.0);
  const DataNS::AnalogsNS::Analogs &a = in.data().frame(1).analogs();
  CHECK(a.subframe(7).channel(1).data() == 10.0 + 7.0 + 100.0);
  CHECK(in.data().frame(0).analogs().subframe(9).channel(0).data() == 9.0);

  CHECK(in.parameters().group("EZC3D").parameter("VERSION").valuesAsString()[0] ==
        "1.7.2");

  const Vector3d cross = Vector3d(1, 2, 3).cross(Vector3d(4, 5, 6));
  CHECK(cross.x() == -3.0 && cross.y() == 6.0 && cross.z() == -3.0);

  return failures == 0 ? 0 : 1;
}
