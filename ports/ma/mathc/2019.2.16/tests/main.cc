#include <cmath>
#include <cstdio>

extern "C" {
#include "mathc.h"
}

static int failures;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                           \
    }                                                       \
  } while (0)

static int near_eq(mfloat_t a, mfloat_t b) { return std::fabs(a - b) < 1e-5f; }

static int vec_eq(const mfloat_t *a, const mfloat_t *b, int n) {
  for (int i = 0; i < n; i++) {
    if (!near_eq(a[i], b[i])) return 0;
  }
  return 1;
}

int main() {
  /* integers */
  mint_t i2[VEC2_SIZE], i3[VEC3_SIZE];
  mint_t ia[VEC3_SIZE] = {1, 2, 3}, ib[VEC3_SIZE] = {4, 5, 6};
  vec2i(i2, -3, -4);
  vec2i_abs(i2, i2);
  CHECK(i2[0] == 3 && i2[1] == 4);
  vec3i_cross(i3, ia, ib);
  CHECK(i3[0] == -3 && i3[1] == 6 && i3[2] == -3);
  CHECK(clampi(15, 0, 10) == 10 && clampi(-5, 0, 10) == 0 && clampi(7, 0, 10) == 7);

  /* vectors */
  mfloat_t a[VEC3_SIZE] = {1, 2, 3}, b[VEC3_SIZE] = {4, 5, 6}, r[VEC3_SIZE];
  mfloat_t sum[VEC3_SIZE] = {5, 7, 9}, cross[VEC3_SIZE] = {-3, 6, -3};
  CHECK(vec_eq(vec3_add(r, a, b), sum, 3));
  CHECK(near_eq(vec3_dot(a, b), 32));
  CHECK(vec_eq(vec3_cross(r, a, b), cross, 3));
  mfloat_t l[VEC3_SIZE] = {2, 3, 6};
  CHECK(near_eq(vec3_length(l), 7));
  CHECK(near_eq(vec3_distance(a, b), std::sqrt(27)));
  mfloat_t n[VEC3_SIZE] = {0, 3, 4}, nexp[VEC3_SIZE] = {0, 0.6f, 0.8f};
  CHECK(vec_eq(vec3_normalize(r, n), nexp, 3));
  mfloat_t x2[VEC2_SIZE] = {1, 0}, r2[VEC2_SIZE], rot[VEC2_SIZE] = {0, 1};
  CHECK(vec_eq(vec2_rotate(r2, x2, MPI_2), rot, 2));
  mfloat_t y2[VEC2_SIZE] = {1, 2}, rot60[VEC2_SIZE] = {0.5f - std::sqrt(3.0f), std::sqrt(3.0f) / 2 + 1};
  CHECK(vec_eq(vec2_rotate(r2, y2, MPI / 3), rot60, 2));
  mfloat_t p0[VEC2_SIZE] = {0, 0}, p1[VEC2_SIZE] = {10, 20}, mid[VEC2_SIZE] = {2.5f, 5};
  CHECK(vec_eq(vec2_lerp(r2, p0, p1, 0.25f), mid, 2));
  CHECK(near_eq(to_degrees(MPI), 180) && near_eq(to_radians(90), MPI_2));

  /* quaternions */
  mfloat_t axis[VEC3_SIZE] = {0, 0, 1}, q[QUAT_SIZE], qq[QUAT_SIZE];
  mfloat_t qz[QUAT_SIZE] = {0, 0, 0.70710678f, 0.70710678f};
  CHECK(vec_eq(quat_from_axis_angle(q, axis, MPI_2), qz, 4));
  mfloat_t q60[QUAT_SIZE] = {0, 0, 0.5f, std::sqrt(3.0f) / 2}, q3[QUAT_SIZE];
  CHECK(vec_eq(quat_from_axis_angle(q3, axis, MPI / 3), q60, 4));
  mfloat_t qpi[QUAT_SIZE] = {0, 0, 1, 0};
  quat_multiply(qq, q, q);
  CHECK(vec_eq(qq, qpi, 4));
  mfloat_t qc[QUAT_SIZE] = {0, 0, -0.70710678f, 0.70710678f};
  CHECK(vec_eq(quat_conjugate(qq, q), qc, 4));
  CHECK(near_eq(quat_length(q), 1) && near_eq(quat_dot(q, q), 1));

  /* matrices */
  mfloat_t m[MAT4_SIZE], t[MAT4_SIZE], p[MAT4_SIZE], ident[MAT4_SIZE];
  mat4_identity(ident);
  mfloat_t d[VEC3_SIZE] = {2, 3, 4};
  mat4_identity(m);
  mat4_scaling(m, m, d);
  CHECK(near_eq(mat4_determinant(m), 24));
  mfloat_t tr[VEC3_SIZE] = {1, 2, 3};
  mat4_translation(t, ident, tr);
  mfloat_t texp[MAT4_SIZE] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 2, 3, 1};
  CHECK(vec_eq(t, texp, 16));
  mat4_inverse(p, t);
  mat4_multiply(p, p, t);
  CHECK(vec_eq(p, ident, 16));
  mat4_identity(m);
  mat4_rotation_z(m, MPI_2);
  mat4_multiply(p, m, m);
  mfloat_t rz[MAT4_SIZE] = {-1, 0, 0, 0, 0, -1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  CHECK(vec_eq(p, rz, 16));
  mfloat_t m2[MAT2_SIZE] = {1, 3, 2, 4}, m2r[MAT2_SIZE], m2c[MAT2_SIZE] = {4, -2, -3, 1};
  CHECK(near_eq(mat2_determinant(m2), -2));
  CHECK(vec_eq(mat2_cofactor(m2r, m2), m2c, 4));
  mfloat_t sym[MAT2_SIZE] = {2, 1, 1, 2}, symi[MAT2_SIZE], syme[MAT2_SIZE] = {2.0f / 3, -1.0f / 3, -1.0f / 3, 2.0f / 3};
  CHECK(vec_eq(mat2_inverse(symi, sym), syme, 4));
  mfloat_t m3[MAT3_SIZE] = {2, 0, 0, 0, 3, 0, 0, 0, 4};
  CHECK(near_eq(mat3_determinant(m3), 24));
  mfloat_t proj[MAT4_SIZE];
  mat4_ortho(proj, 0, 4, 0, 2, -1, 1);
  CHECK(near_eq(proj[0], 0.5f) && near_eq(proj[5], 1) && near_eq(proj[10], -1));
  CHECK(near_eq(proj[12], -1) && near_eq(proj[13], -1) && near_eq(proj[15], 1));

  /* struct API */
  struct vec3 sa = svec3(1, 2, 3), sb = svec3(4, 5, 6);
  struct vec3 sc = svec3_cross(sa, sb);
  CHECK(near_eq(sc.x, -3) && near_eq(sc.y, 6) && near_eq(sc.z, -3));
  CHECK(near_eq(svec3_dot(sa, sb), 32));

  if (failures == 0) printf("mathc ok\n");
  return failures != 0;
}
