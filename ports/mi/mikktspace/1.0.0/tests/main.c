/* mikktspace: tangents and signs of a unit quad, with and without mirrored u. */
#include <math.h>
#include <stdio.h>

#include <mikktspace.h>

typedef struct {
  float uv[4][2];
  float tangent[4][3];
  float sign[4];
  float bitangent[4][3];
  int preserving[4];
  int basic_calls;
  int full_calls;
} Mesh;

static const float kPos[4][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};

static int num_faces(const SMikkTSpaceContext *c) {
  (void)c;
  return 1;
}
static int num_verts(const SMikkTSpaceContext *c, const int f) {
  (void)c;
  (void)f;
  return 4;
}
static void get_pos(const SMikkTSpaceContext *c, float out[], const int f,
                    const int v) {
  int k;
  (void)c;
  (void)f;
  for (k = 0; k < 3; ++k) out[k] = kPos[v][k];
}
static void get_normal(const SMikkTSpaceContext *c, float out[], const int f,
                       const int v) {
  (void)c;
  (void)f;
  (void)v;
  out[0] = 0;
  out[1] = 0;
  out[2] = 1;
}
static void get_uv(const SMikkTSpaceContext *c, float out[], const int f,
                   const int v) {
  const Mesh *m = (const Mesh *)c->m_pUserData;
  (void)f;
  out[0] = m->uv[v][0];
  out[1] = m->uv[v][1];
}
static void set_basic(const SMikkTSpaceContext *c, const float t[],
                      const float sign, const int f, const int v) {
  Mesh *m = (Mesh *)c->m_pUserData;
  int k;
  (void)f;
  for (k = 0; k < 3; ++k) m->tangent[v][k] = t[k];
  m->sign[v] = sign;
  ++m->basic_calls;
}
static void set_full(const SMikkTSpaceContext *c, const float t[],
                     const float b[], const float mag_s, const float mag_t,
                     const tbool preserving, const int f, const int v) {
  Mesh *m = (Mesh *)c->m_pUserData;
  int k;
  (void)t;
  (void)mag_s;
  (void)mag_t;
  (void)f;
  for (k = 0; k < 3; ++k) m->bitangent[v][k] = b[k];
  m->preserving[v] = preserving;
  ++m->full_calls;
}

static int failures = 0;
#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #cond); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static int near_to(float a, float b) { return fabsf(a - b) < 1e-5f; }

static void run(Mesh *m, int mirror, float expect_tx, float expect_sign) {
  SMikkTSpaceInterface iface = {num_faces, num_verts, get_pos,   get_normal,
                                get_uv,    set_basic, set_full};
  SMikkTSpaceContext ctx;
  int i;
  ctx.m_pInterface = &iface;
  ctx.m_pUserData = m;
  for (i = 0; i < 4; ++i) {
    m->uv[i][0] = mirror ? 1.0f - kPos[i][0] : kPos[i][0];
    m->uv[i][1] = kPos[i][1];
  }
  CHECK(genTangSpaceDefault(&ctx) == 1);
  CHECK(m->basic_calls == 4);
  CHECK(m->full_calls == 4);
  for (i = 0; i < 4; ++i) {
    CHECK(near_to(m->tangent[i][0], expect_tx));
    CHECK(near_to(m->tangent[i][1], 0.0f));
    CHECK(near_to(m->tangent[i][2], 0.0f));
    CHECK(near_to(m->sign[i], expect_sign));
    CHECK(m->preserving[i] == (expect_sign > 0));
    CHECK(near_to(m->bitangent[i][1], 1.0f));
  }
}

int main(void) {
  static Mesh a, b;
  run(&a, 0, 1.0f, 1.0f);
  run(&b, 1, -1.0f, -1.0f);
  if (failures) return 1;
  puts("mikktspace C ok");
  return 0;
}
