// mikktspace from C++: tangents and signs of a unit quad, normal and mirrored u.
#include <cmath>
#include <cstdio>

#include <mikktspace.h>

namespace {

struct Mesh {
  float uv[4][2];
  float tangent[4][3];
  float sign[4];
  float bitangent[4][3];
  int preserving[4];
  int basic_calls;
  int full_calls;
};

const float kPos[4][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};

Mesh &mesh(const SMikkTSpaceContext *c) {
  return *static_cast<Mesh *>(c->m_pUserData);
}

int failures = 0;
#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__, \
                   #cond);                                              \
      ++failures;                                                       \
    }                                                                   \
  } while (0)

bool near_to(float a, float b) { return std::fabs(a - b) < 1e-5f; }

int num_faces(const SMikkTSpaceContext *) { return 1; }
int num_verts(const SMikkTSpaceContext *, int) { return 4; }
void get_pos(const SMikkTSpaceContext *, float out[], int, int v) {
  for (int k = 0; k < 3; ++k) out[k] = kPos[v][k];
}
void get_normal(const SMikkTSpaceContext *, float out[], int, int) {
  out[0] = 0;
  out[1] = 0;
  out[2] = 1;
}
void get_uv(const SMikkTSpaceContext *c, float out[], int, int v) {
  out[0] = mesh(c).uv[v][0];
  out[1] = mesh(c).uv[v][1];
}
void set_basic(const SMikkTSpaceContext *c, const float t[], float sign, int,
               int v) {
  for (int k = 0; k < 3; ++k) mesh(c).tangent[v][k] = t[k];
  mesh(c).sign[v] = sign;
  ++mesh(c).basic_calls;
}
void set_full(const SMikkTSpaceContext *c, const float[], const float b[],
              float, float, tbool preserving, int, int v) {
  for (int k = 0; k < 3; ++k) mesh(c).bitangent[v][k] = b[k];
  mesh(c).preserving[v] = preserving;
  ++mesh(c).full_calls;
}

void run(bool mirror, float expect_tx, float expect_sign) {
  static Mesh m;
  m = Mesh();
  SMikkTSpaceInterface iface = {num_faces, num_verts, get_pos,  get_normal,
                                get_uv,    set_basic, set_full};
  SMikkTSpaceContext ctx = {&iface, &m};
  for (int i = 0; i < 4; ++i) {
    m.uv[i][0] = mirror ? 1.0f - kPos[i][0] : kPos[i][0];
    m.uv[i][1] = kPos[i][1];
  }
  CHECK(genTangSpaceDefault(&ctx) == 1);
  CHECK(m.basic_calls == 4);
  CHECK(m.full_calls == 4);
  for (int i = 0; i < 4; ++i) {
    CHECK(near_to(m.tangent[i][0], expect_tx));
    CHECK(near_to(m.tangent[i][1], 0.0f));
    CHECK(near_to(m.tangent[i][2], 0.0f));
    CHECK(near_to(m.sign[i], expect_sign));
    CHECK(m.preserving[i] == (expect_sign > 0));
    CHECK(near_to(m.bitangent[i][1], 1.0f));
  }
}

}  // namespace

int main() {
  run(false, 1.0f, 1.0f);
  run(true, -1.0f, -1.0f);
  if (failures) return 1;
  std::puts("mikktspace C++ ok");
  return 0;
}
