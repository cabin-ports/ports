#include <miniply.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures = 0;
static const char* current = "";

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "%s: line %d: %s\n", current, __LINE__, #cond);  \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

static const float kPos[4][3] = {
    {0.f, 0.f, 0.f}, {1.f, 0.f, 0.f}, {1.f, 1.f, 0.f}, {0.f, 1.f, 0.f}};
// A triangle, then a quad: 3 triangles after triangulation.
static const std::int32_t kFaces[2][4] = {{0, 1, 2, -1}, {0, 1, 2, 3}};
static const int kFaceSize[2] = {3, 4};
static const std::int32_t kMaterial[2] = {7, 9};

static void put_u32(std::string& s, std::uint32_t v, bool big) {
  for (int i = 0; i < 4; ++i) {
    int shift = big ? 24 - 8 * i : 8 * i;
    s.push_back(static_cast<char>((v >> shift) & 0xFF));
  }
}

static std::string make_ascii() {
  std::string s =
      "ply\nformat ascii 1.0\nelement vertex 4\nproperty float x\n"
      "property float y\nproperty float z\nelement face 2\n"
      "property list uchar int vertex_indices\nproperty int material\nend_header\n";
  s += "0 0 0\n1 0 0\n1 1 0\n0 1 0\n3 0 1 2 7\n4 0 1 2 3 9\n";
  return s;
}

static std::string make_binary(bool big) {
  std::string s = std::string("ply\nformat ") +
                  (big ? "binary_big_endian" : "binary_little_endian") +
                  " 1.0\nelement vertex 4\nproperty float x\nproperty float y\n"
                  "property float z\nelement face 2\n"
                  "property list uchar int vertex_indices\nproperty int material\nend_header\n";
  for (const auto& p : kPos) {
    for (float c : p) {
      std::uint32_t bits;
      std::memcpy(&bits, &c, 4);
      put_u32(s, bits, big);
    }
  }
  for (int f = 0; f < 2; ++f) {
    s.push_back(static_cast<char>(kFaceSize[f]));
    for (int i = 0; i < kFaceSize[f]; ++i)
      put_u32(s, static_cast<std::uint32_t>(kFaces[f][i]), big);
    put_u32(s, static_cast<std::uint32_t>(kMaterial[f]), big);
  }
  return s;
}

static void read_and_check(const char* name, const std::string& content,
                           miniply::PLYFileType type) {
  current = name;
  std::FILE* f = std::fopen(name, "wb");
  if (!f) {
    std::fprintf(stderr, "cannot write %s\n", name);
    ++failures;
    return;
  }
  std::fwrite(content.data(), 1, content.size(), f);
  std::fclose(f);

  {
    miniply::PLYReader reader(name);
    CHECK(reader.valid());
    CHECK(reader.file_type() == type);
    CHECK(reader.version_major() == 1 && reader.version_minor() == 0);
    CHECK(reader.num_elements() == 2);

    std::vector<float> pos;
    std::vector<std::int32_t> indices;
    std::vector<std::int32_t> triangles;
    std::vector<std::int32_t> material;
    std::vector<std::uint32_t> counts;
    bool sawVertex = false, sawFace = false;
    for (; reader.has_element(); reader.next_element()) {
      if (reader.element_is(miniply::kPLYVertexElement)) {
        CHECK(reader.load_element());
        CHECK(reader.num_rows() == 4);
        std::uint32_t idx[3];
        CHECK(reader.find_pos(idx));
        CHECK(reader.find_property("nonexistent") == miniply::kInvalidIndex);
        pos.resize(4 * 3);
        CHECK(reader.extract_properties(idx, 3, miniply::PLYPropertyType::Float,
                                        pos.data()));
        sawVertex = true;
      } else if (reader.element_is(miniply::kPLYFaceElement)) {
        CHECK(reader.load_element());
        CHECK(reader.num_rows() == 2);
        std::uint32_t idx;
        CHECK(reader.find_indices(&idx));
        CHECK(reader.requires_triangulation(idx));
        CHECK(reader.num_triangles(idx) == 3);
        CHECK(reader.sum_of_list_counts(idx) == 7);
        const std::uint32_t* c = reader.get_list_counts(idx);
        counts.assign(c, c + 2);
        indices.resize(7);
        CHECK(reader.extract_list_property(
            idx, miniply::PLYPropertyType::Int, indices.data()));
        triangles.resize(9);
        CHECK(reader.extract_triangles(idx, pos.data(), 4,
                                       miniply::PLYPropertyType::Int,
                                       triangles.data()));
        std::uint32_t mat = reader.find_property("material");
        CHECK(mat != miniply::kInvalidIndex);
        material.resize(2);
        CHECK(reader.extract_properties(&mat, 1, miniply::PLYPropertyType::Int,
                                        material.data()));
        sawFace = true;
      }
    }
    CHECK(sawVertex && sawFace);
    CHECK(pos.size() == 12);
    for (int v = 0; v < 4 && pos.size() == 12; ++v)
      for (int c = 0; c < 3; ++c) CHECK(pos[v * 3 + c] == kPos[v][c]);
    CHECK(material.size() == 2 && material[0] == 7 && material[1] == 9);
    CHECK(counts.size() == 2 && counts[0] == 3 && counts[1] == 4);
    const std::int32_t expectIndices[7] = {0, 1, 2, 0, 1, 2, 3};
    for (int i = 0; i < 7 && indices.size() == 7; ++i)
      CHECK(indices[i] == expectIndices[i]);
    // The triangle is copied; the quad becomes two triangles covering it.
    CHECK(triangles.size() == 9);
    if (triangles.size() == 9) {
      CHECK(triangles[0] == 0 && triangles[1] == 1 && triangles[2] == 2);
      float area = 0.f;
      for (int t = 1; t < 3; ++t) {
        const float* a = &pos[triangles[t * 3] * 3];
        const float* b = &pos[triangles[t * 3 + 1] * 3];
        const float* c = &pos[triangles[t * 3 + 2] * 3];
        float cross =
            (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        area += (cross < 0 ? -cross : cross) / 2.f;
      }
      CHECK(area == 1.f);
    }
  }
  std::remove(name);
}

int main() {
  read_and_check("miniply-test-ascii.ply", make_ascii(),
                 miniply::PLYFileType::ASCII);
  read_and_check("miniply-test-le.ply", make_binary(false),
                 miniply::PLYFileType::Binary);
  read_and_check("miniply-test-be.ply", make_binary(true),
                 miniply::PLYFileType::BinaryBigEndian);

  current = "missing";
  {
    miniply::PLYReader missing("miniply-test-does-not-exist.ply");
    CHECK(!missing.valid());
  }

  current = "triangulate_polygon";
  const float square[4 * 3] = {0, 0, 0, 1, 0, 0, 1, 1, 0, 0, 1, 0};
  const int poly[4] = {0, 1, 2, 3};
  int dst[6] = {-1, -1, -1, -1, -1, -1};
  CHECK(miniply::triangulate_polygon(4, square, 4, poly, dst) == 2);
  const int expect[6] = {0, 1, 3, 2, 3, 1};
  for (int i = 0; i < 6; ++i) CHECK(dst[i] == expect[i]);

  if (failures) return 1;
  std::puts("ok");
  return 0;
}
