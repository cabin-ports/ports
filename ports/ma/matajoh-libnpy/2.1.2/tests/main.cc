#include <npy/npy.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__,  \
                   #cond);                                                   \
      return 1;                                                              \
    }                                                                        \
  } while (0)

static std::uint32_t crc32_of(const std::string &s) {
  std::uint32_t crc = 0xffffffffu;
  for (unsigned char c : s) {
    crc ^= c;
    for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

int main() {
  npy::tensor<float> a({2, 3});
  float v = 0;
  for (auto &x : a) x = v++;

  // The NPY header and little-endian payload are byte-exact.
  std::ostringstream out;
  npy::save(out, a, npy::endian_t::LITTLE);
  const std::string bytes = out.str();
  CHECK(bytes.compare(0, 8, "\x93NUMPY\x01\x00", 8) == 0);
  CHECK(bytes.find("'descr': '<f4'") != std::string::npos);
  CHECK(bytes.find("'fortran_order': False") != std::string::npos);
  CHECK(bytes.find("'shape': (2, 3)") != std::string::npos);
  const unsigned char one[4] = {0x00, 0x00, 0x80, 0x3f};  // 1.0f, element 1
  CHECK(bytes.compare(bytes.size() - 20, 4, reinterpret_cast<const char *>(one), 4) == 0);

  std::istringstream in(bytes);
  auto b = npy::load<npy::tensor<float>>(in);
  CHECK(b.ndim() == 2 && b.shape(0) == 2 && b.shape(1) == 3);
  CHECK(b.dtype(npy::endian_t::LITTLE) == "<f4");
  for (size_t i = 0; i < 2; ++i)
    for (size_t j = 0; j < 3; ++j)
      CHECK((b(std::vector<size_t>{i, j}) == static_cast<float>(i * 3 + j)));

  // File round trip.
  const std::string path =
      (std::filesystem::temp_directory_path() / "matajoh_libnpy_test.npy").string();
  npy::tensor<std::int32_t> c({4});
  for (size_t i = 0; i < 4; ++i) c(std::vector<size_t>{i}) = static_cast<std::int32_t>(i * 100 - 150);
  npy::save(path, c);
  auto d = npy::load<npy::tensor<std::int32_t>>(path);
  std::filesystem::remove(path);
  CHECK(d.size() == 4);
  for (size_t i = 0; i < 4; ++i)
    CHECK(d(std::vector<size_t>{i}) == static_cast<std::int32_t>(i * 100 - 150));

  // NPZ with a compressible entry, stored and deflated.
  npy::tensor<double> z({1000});
  for (size_t i = 0; i < 1000; ++i) z(std::vector<size_t>{i}) = static_cast<double>(i % 7);
  npy::npzstringwriter stored(npy::compression_method_t::STORED);
  stored.write("z", z);
  stored.write("a", a);
  stored.close();
  npy::npzstringwriter packed(npy::compression_method_t::DEFLATED);
  packed.write("z", z);
  packed.write("a", a);
  packed.close();
  CHECK(packed.str().size() < stored.str().size() / 2);

  // The first local file header records the CRC-32 of the stored entry.
  std::ostringstream entry;
  npy::save(entry, z);
  const std::string zip = stored.str();
  CHECK(zip.compare(0, 4, "PK\x03\x04", 4) == 0);
  std::uint32_t recorded = 0;
  for (int k = 3; k >= 0; --k) recorded = (recorded << 8) | static_cast<unsigned char>(zip[14 + k]);
  CHECK(recorded == crc32_of(entry.str()));

  for (const std::string &blob : {stored.str(), packed.str()}) {
    npy::npzstringreader reader(blob);
    CHECK(reader.keys().size() == 2);
    CHECK(reader.contains("z.npy") && reader.contains("a.npy"));
    CHECK(reader.peek("z.npy").shape == std::vector<size_t>{1000});
    auto z2 = reader.read<npy::tensor<double>>("z.npy");
    for (size_t i = 0; i < 1000; ++i)
      CHECK(z2(std::vector<size_t>{i}) == static_cast<double>(i % 7));
    auto a2 = reader.read<npy::tensor<float>>("a.npy");
    CHECK(a2(std::vector<size_t>{1, 2}) == 5.0f);
  }
  return 0;
}
