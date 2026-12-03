#include <libics.hpp>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

#ifdef _WIN32
const char sep = '\\';
#else
const char sep = '/';
#endif

std::string test_path(const char *name) {
  const char *dir = std::getenv("TMPDIR");
  if (dir == nullptr || *dir == '\0') dir = std::getenv("TEMP");
  if (dir == nullptr || *dir == '\0') dir = ".";
  return std::string(dir) + sep + name;
}

void round_trip(const char *name, ics::Compression compr) {
  const std::vector<unsigned short> pixels = {10, 20, 30, 40, 50, 60};
  const std::string file = test_path(name) + ".ics";

  ics::ICS w(file, "w2");
  w.SetLayout(ics::DataType::UInt16, {3, 2});
  w.SetData(pixels.data(), pixels.size() * sizeof(unsigned short));
  w.SetCompression(compr, 6);
  w.AddHistoryString("note", "hello");
  w.Close();  // pixels outlive the close

  ics::ICS r(file, "r");
  const ics::ICS::Layout layout = r.GetLayout();
  check(layout.dataType == ics::DataType::UInt16, "data type");
  check(layout.dimensions == std::vector<std::size_t>({3, 2}), "dimensions");
  check(r.GetDataSize() == 12 && r.GetImelSize() == 2 && r.GetImageSize() == 6,
        "sizes");
  std::vector<unsigned short> out(6, 0);
  r.GetData(out.data(), 12);
  check(out == pixels, "pixel values");
  check(r.GetNumHistoryStrings() == 1, "history count");
  ics::HistoryIterator it = r.NewHistoryIterator("note");
  check(it.String() == "note\thello", "history entry");
  r.Close();
  std::remove(file.c_str());
}

}  // namespace

int main() {
  round_trip("cabin-libics-cpp", ics::Compression::Uncompressed);
  round_trip("cabin-libics-cpp-z", ics::Compression::GZip);

  bool threw = false;
  try {
    ics::ICS missing(test_path("cabin-libics-cpp-missing.ics"), "r");
  } catch (const std::runtime_error &) {
    threw = true;
  }
  check(threw, "missing file throws");

  if (failures != 0) return 1;
  std::puts("libics C++ OK");
  return 0;
}
