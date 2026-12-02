// dime: a DXF file with a LINE and a CIRCLE reads into a model whose entities
// carry their exact coordinates, radius and layers, and extract the expected
// geometry; the model written back with dimeOutput reads to the same entities;
// dime_isinf, dime_isnan and dime_finite classify doubles.  C++98, as the
// headers allow.
#include <dime/Base.h>
#include <dime/Basic.h>
#include <dime/Input.h>
#include <dime/Layer.h>
#include <dime/Model.h>
#include <dime/Output.h>
#include <dime/entities/Circle.h>
#include <dime/entities/Entity.h>
#include <dime/entities/Line.h>
#include <dime/util/Array.h>
#include <dime/util/Linear.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

#ifdef _WIN32
#  include <windows.h>
#else
#  include <unistd.h>
#endif

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

// One LINE on layer 0 from (1, 2, 0) to (4, 6, 0), and one CIRCLE on layer
// WALLS centred at (3, -2, 0) with radius 2.5; every value is exact in float.
const char kDxf[] =
    "  0\nSECTION\n  2\nENTITIES\n"
    "  0\nLINE\n  8\n0\n 10\n1.0\n 20\n2.0\n 30\n0.0\n"
    " 11\n4.0\n 21\n6.0\n 31\n0.0\n"
    "  0\nCIRCLE\n  8\nWALLS\n 10\n3.0\n 20\n-2.0\n 30\n0.0\n 40\n2.5\n"
    "  0\nENDSEC\n  0\nEOF\n";

// Reserves a new file in the temporary directory.
bool temp_path(std::string& path) {
#ifdef _WIN32
  char dir[MAX_PATH + 1];
  char name[MAX_PATH];
  if (GetTempPathA(MAX_PATH + 1, dir) == 0 ||
      GetTempFileNameA(dir, "dxf", 0, name) == 0) {
    return false;
  }
  path = name;
  return true;
#else
  const char* dir = std::getenv("TMPDIR");
  path = std::string(dir && *dir ? dir : "/tmp") + "/dime-test-XXXXXX";
  const int fd = mkstemp(&path[0]);
  return fd >= 0 && close(fd) == 0;
#endif
}

bool same(const dimeVec3f& v, dxfdouble x, dxfdouble y, dxfdouble z) {
  return v.x == x && v.y == y && v.z == z;
}

struct Seen {
  int lines;
  int circles;
  int others;
  std::string lineName;
  dimeVec3f start;
  dimeVec3f end;
  std::string lineLayer;
  std::string circleName;
  dimeVec3f center;
  dxfdouble radius;
  std::string circleLayer;
  dimeEntity::GeometryType lineGeometry;
  int lineVertices;
  dimeEntity::GeometryType circleGeometry;
  int circleVertices;
  dimeVec3f circleFirst;
  dimeVec3f circleLast;

  Seen()
      : lines(0), circles(0), others(0), start(0, 0, 0), end(0, 0, 0),
        center(0, 0, 0), radius(0), lineGeometry(dimeEntity::NONE),
        lineVertices(0), circleGeometry(dimeEntity::NONE), circleVertices(0),
        circleFirst(0, 0, 0), circleLast(0, 0, 0) {}
};

bool collect(const dimeState* const, dimeEntity* entity, void* data) {
  Seen& seen = *static_cast<Seen*>(data);
  dimeArray<dimeVec3f> verts;
  dimeArray<int> indices;
  dimeVec3f extrusion;
  dxfdouble thickness;
  if (entity->typeId() == dimeBase::dimeLineType) {
    const dimeLine* line = static_cast<const dimeLine*>(entity);
    ++seen.lines;
    seen.lineName = entity->getEntityName();
    seen.start = line->getCoords(0);
    seen.end = line->getCoords(1);
    seen.lineLayer = entity->getLayerName();
    seen.lineGeometry =
        entity->extractGeometry(verts, indices, extrusion, thickness);
    seen.lineVertices = verts.count();
  } else if (entity->typeId() == dimeBase::dimeCircleType) {
    const dimeCircle* circle = static_cast<const dimeCircle*>(entity);
    ++seen.circles;
    seen.circleName = entity->getEntityName();
    seen.center = circle->getCenter();
    seen.radius = circle->getRadius();
    seen.circleLayer = entity->getLayerName();
    seen.circleGeometry =
        entity->extractGeometry(verts, indices, extrusion, thickness);
    seen.circleVertices = verts.count();
    if (verts.count() > 0) {
      seen.circleFirst = verts[0];
      seen.circleLast = verts[verts.count() - 1];
    }
  } else {
    ++seen.others;
  }
  return true;
}

// Reads path into model and checks its two entities; writes the model to
// out_path when it is not empty.
void read_and_check(const std::string& path, const std::string& out_path) {
  dimeInput in;
  CHECK(in.setFile(path.c_str()));
  dimeModel model;
  CHECK(model.read(&in));

  Seen seen;
  CHECK(model.traverseEntities(collect, &seen));
  CHECK(seen.lines == 1);
  CHECK(seen.circles == 1);
  CHECK(seen.others == 0);

  CHECK(seen.lineName == "LINE");
  CHECK(same(seen.start, 1, 2, 0));
  CHECK(same(seen.end, 4, 6, 0));
  CHECK((seen.end - seen.start).length() == 5);
  CHECK(seen.lineLayer == "0");
  CHECK(seen.lineGeometry == dimeEntity::LINES);
  CHECK(seen.lineVertices == 2);

  CHECK(seen.circleName == "CIRCLE");
  CHECK(same(seen.center, 3, -2, 0));
  CHECK(seen.radius == 2.5f);
  CHECK(seen.circleLayer == "WALLS");
  // 16 points from angle 0, closed by repeating the first.
  CHECK(seen.circleGeometry == dimeEntity::LINES);
  CHECK(seen.circleVertices == 17);
  CHECK(same(seen.circleFirst, 5.5f, -2, 0));
  CHECK(same(seen.circleLast, 5.5f, -2, 0));

  const dimeLayer* walls = model.getLayer("WALLS");
  CHECK(walls != NULL);
  if (walls != NULL) {
    CHECK(std::strcmp(walls->getLayerName(), "WALLS") == 0);
  }
  CHECK(model.getLayer("MISSING") == NULL);

  if (!out_path.empty()) {
    dimeOutput out;
    CHECK(out.setFilename(out_path.c_str()));
    CHECK(model.write(&out));
  }
}

}  // namespace

int main() {
  std::string path;
  std::string copy;
  if (!temp_path(path) || !temp_path(copy)) {
    std::fprintf(stderr, "main.cc: cannot reserve temporary files\n");
    return 1;
  }

  std::FILE* f = std::fopen(path.c_str(), "wb");
  CHECK(f != NULL);
  if (f != NULL) {
    CHECK(std::fputs(kDxf, f) >= 0);
    CHECK(std::fclose(f) == 0);
  }

  read_and_check(path, copy);
  // dimeOutput's destructor has closed the copy; it reads back the same.
  read_and_check(copy, std::string());

  const double infinity = HUGE_VAL;
  const double not_a_number = std::numeric_limits<double>::quiet_NaN();
  CHECK(dime_isinf(infinity) != 0);
  CHECK(dime_isinf(-infinity) != 0);
  CHECK(dime_isinf(1.5) == 0);
  CHECK(dime_isnan(not_a_number) != 0);
  CHECK(dime_isnan(1.5) == 0);
  CHECK(dime_finite(1.5) != 0);
  CHECK(dime_finite(infinity) == 0);
  CHECK(dime_finite(not_a_number) == 0);

  std::remove(path.c_str());
  std::remove(copy.c_str());

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("dime: ok");
  return 0;
}
