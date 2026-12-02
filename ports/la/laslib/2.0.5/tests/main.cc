#include "lasreader.hpp"
#include "lasreader_las.hpp"
#include "laswriter.hpp"

#include <cstdio>
#include <filesystem>
#include <iostream>
#include <random>
#include <string>

namespace {

struct Point {
  double x, y, z;
  I32 X, Y, Z;
};

const Point kPoints[] = {
    {1.25, 2.50, 3.75, 125, 250, 375},
    {10.00, -2.00, 0.50, 1000, -200, 50},
    {0.01, 0.02, 0.03, 1, 2, 3},
};

int failures = 0;

void check(bool ok, const char* file, const char* what) {
  if (!ok) {
    std::cerr << "laslib: " << file << ": " << what << '\n';
    ++failures;
  }
}

void write_file(const char* name) {
  LASheader header;
  header.point_data_format = 1;
  header.point_data_record_length = 28;
  header.x_scale_factor = header.y_scale_factor = header.z_scale_factor = 0.01;
  header.x_offset = header.y_offset = header.z_offset = 0.0;

  LASwriteOpener opener;
  opener.set_file_name(name);
  LASwriter* writer = opener.open(&header);
  check(writer != nullptr, name, "open for writing");
  if (writer == nullptr) return;

  LASpoint point;
  point.init(&header, header.point_data_format, header.point_data_record_length, 0);
  for (const Point& p : kPoints) {
    point.set_x(p.x);
    point.set_y(p.y);
    point.set_z(p.z);
    check(writer->write_point(&point), name, "write_point");
    writer->update_inventory(&point);
  }
  check(writer->update_header(&header, TRUE), name, "update_header");
  writer->close();
  delete writer;
}

void read_file(const char* name, bool compressed) {
  LASreadOpener opener;
  check(opener.add_file_name(name), name, "add_file_name");
  LASreader* reader = opener.open();
  check(reader != nullptr, name, "open for reading");
  if (reader == nullptr) return;

  const LASheader& h = reader->header;
  check(h.number_of_point_records == 3, name, "number_of_point_records");
  check(reader->npoints == 3, name, "npoints");
  check(h.is_compressed() == (compressed ? TRUE : FALSE), name, "compressed flag");
  check(h.min_x == 0.01 && h.max_x == 10.00, name, "x bounds");
  check(h.min_y == -2.00 && h.max_y == 2.50, name, "y bounds");
  check(h.min_z == 0.03 && h.max_z == 3.75, name, "z bounds");

  int n = 0;
  while (reader->read_point()) {
    if (n < 3) {
      const Point& p = kPoints[n];
      const LASpoint& q = reader->point;
      check(q.get_X() == p.X && q.get_Y() == p.Y && q.get_Z() == p.Z, name, "integer coordinates");
      check(q.get_x() == p.x && q.get_y() == p.y && q.get_z() == p.z, name, "coordinates");
    }
    ++n;
  }
  check(n == 3, name, "points read");
  reader->close();
  delete reader;
}

}  // namespace

int main() {
  // laserror() exits the process by default; a library caller turns that off.
  halt_on_error(false);

  // The working directory may not be writable; a fresh directory keeps
  // concurrent runs apart.
  std::filesystem::path dir;
  std::random_device random;
  do {
    dir = std::filesystem::temp_directory_path() / ("laslib-test-" + std::to_string(random()));
  } while (!std::filesystem::create_directory(dir));
  const std::string laz_path = (dir / "laslib-test.laz").string();
  const std::string las_path = (dir / "laslib-test.las").string();
  const std::string missing_path = (dir / "laslib-test-missing.las").string();
  const char* laz = laz_path.c_str();
  const char* las = las_path.c_str();
  const char* missing = missing_path.c_str();
  write_file(laz);
  write_file(las);
  read_file(laz, true);
  read_file(las, false);

  LASreadOpener opener;
  check(!opener.add_file_name(missing), missing, "add_file_name of a missing file");
  check(opener.open() == nullptr, missing, "open of a missing file");
  LASreaderLAS direct(&opener);
  check(!direct.open(missing), missing, "LASreaderLAS::open of a missing file");

  check(std::remove(laz) == 0, laz, "remove");
  check(std::remove(las) == 0, las, "remove");
  check(std::filesystem::remove(dir), dir.string().c_str(), "remove");
  return failures == 0 ? 0 : 1;
}
