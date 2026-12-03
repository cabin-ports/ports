#include <cstdio>
#include <cstdlib>
#include <string>
#include <libdxfrw.h>

#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      std::exit(1);                                                      \
    }                                                                    \
  } while (0)

class Iface : public DRW_Interface {
 public:
  dxfRW* rw = nullptr;
  int lines = 0, circles = 0;
  DRW_Line line;
  DRW_Circle circle;

  void writeEntities() override {
    DRW_Line l;
    l.basePoint = DRW_Coord(1, 2, 0);
    l.secPoint = DRW_Coord(3, 4, 0);
    CHECK(rw->writeLine(&l));
    DRW_Circle c;
    c.basePoint = DRW_Coord(5, 6, 0);
    c.radious = 2.5;
    CHECK(rw->writeCircle(&c));
  }
  void addLine(const DRW_Line& d) override { ++lines; line = d; }
  void addCircle(const DRW_Circle& d) override { ++circles; circle = d; }

  void addHeader(const DRW_Header*) override {}
  void addLType(const DRW_LType&) override {}
  void addLayer(const DRW_Layer&) override {}
  void addDimStyle(const DRW_Dimstyle&) override {}
  void addVport(const DRW_Vport&) override {}
  void addTextStyle(const DRW_Textstyle&) override {}
  void addAppId(const DRW_AppId&) override {}
  void addBlock(const DRW_Block&) override {}
  void setBlock(const int) override {}
  void endBlock() override {}
  void addPoint(const DRW_Point&) override {}
  void addRay(const DRW_Ray&) override {}
  void addXline(const DRW_Xline&) override {}
  void addArc(const DRW_Arc&) override {}
  void addEllipse(const DRW_Ellipse&) override {}
  void addLWPolyline(const DRW_LWPolyline&) override {}
  void addPolyline(const DRW_Polyline&) override {}
  void addSpline(const DRW_Spline*) override {}
  void addKnot(const DRW_Entity&) override {}
  void addInsert(const DRW_Insert&) override {}
  void addTrace(const DRW_Trace&) override {}
  void add3dFace(const DRW_3Dface&) override {}
  void addSolid(const DRW_Solid&) override {}
  void addMText(const DRW_MText&) override {}
  void addText(const DRW_Text&) override {}
  void addDimAlign(const DRW_DimAligned*) override {}
  void addDimLinear(const DRW_DimLinear*) override {}
  void addDimRadial(const DRW_DimRadial*) override {}
  void addDimDiametric(const DRW_DimDiametric*) override {}
  void addDimAngular(const DRW_DimAngular*) override {}
  void addDimAngular3P(const DRW_DimAngular3p*) override {}
  void addDimOrdinate(const DRW_DimOrdinate*) override {}
  void addLeader(const DRW_Leader*) override {}
  void addHatch(const DRW_Hatch*) override {}
  void addViewport(const DRW_Viewport&) override {}
  void addImage(const DRW_Image*) override {}
  void linkImage(const DRW_ImageDef*) override {}
  void addComment(const char*) override {}
  void addPlotSettings(const DRW_PlotSettings*) override {}
  void writeHeader(DRW_Header&) override {}
  void writeBlocks() override {}
  void writeBlockRecords() override {}
  void writeLTypes() override {}
  void writeLayers() override {}
  void writeTextstyles() override {}
  void writeVports() override {}
  void writeDimstyles() override {}
  void writeObjects() override {}
  void writeAppId() override {}
};

// The working directory can be read-only, so the files go in the temp directory.
static std::string temp_path(const char* name) {
  const char* dir = std::getenv("TMPDIR");
  if (!dir) dir = std::getenv("TEMP");
  return std::string(dir ? dir : ".") + "/" + name;
}

static void round_trip(const char* base, bool binary, DRW::Version version) {
  const std::string name = temp_path(base);
  {
    Iface w;
    dxfRW out(name.c_str());
    w.rw = &out;
    CHECK(out.write(&w, version, binary));
  }
  Iface r;
  dxfRW in(name.c_str());
  r.rw = &in;
  CHECK(in.read(&r, false));
  CHECK(r.lines == 1);
  CHECK(r.line.basePoint.x == 1.0 && r.line.basePoint.y == 2.0);
  CHECK(r.line.secPoint.x == 3.0 && r.line.secPoint.y == 4.0);
  CHECK(r.circles == 1);
  CHECK(r.circle.basePoint.x == 5.0 && r.circle.basePoint.y == 6.0);
  CHECK(r.circle.radious == 2.5);
  std::remove(name.c_str());
}

int main() {
  round_trip("cabin_test_ascii.dxf", false, DRW::AC1015);
  round_trip("cabin_test_binary.dxf", true, DRW::AC1009);
  return 0;
}
