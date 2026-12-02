#include <cmath>
#include <cstdio>

#include <cqrlib.h>

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                           \
    }                                                                     \
  } while (0)

#define NEAR(a, b) (std::fabs((a) - (b)) < 1e-12)

int main() {
  typedef CPPQR<> Q;

  const Q a(1., 2., 3., 4.);
  const Q b(5., 6., 7., 8.);
  const Q p = a * b;
  CHECK(p.GetW() == -60. && p.GetX() == 12. && p.GetY() == 30. &&
        p.GetZ() == 24.);

  CHECK(a.Normsq() == 30.);
  CHECK(Q(1., 2., 2., 4.).Norm() == 5.);

  // A quarter turn about +z takes +x to +y.
  const double pi = 3.14159265358979323846;
  const double axis[3] = {0., 0., 1.};
  const double v[3] = {1., 0., 0.};
  double w[3];
  Q r = Q::Axis2Quaternion(axis, pi / 2.);
  CHECK(NEAR(r.GetW(), std::sqrt(0.5)) && NEAR(r.GetZ(), std::sqrt(0.5)));
  r.RotateByQuaternion(w, v);
  CHECK(NEAR(w[0], 0.) && NEAR(w[1], 1.) && NEAR(w[2], 0.));

  // The C API is declared extern "C" in the same header.
  CQRQuaternionHandle c;
  CHECK(CQRCreateQuaternion(&c, 1., 2., 2., 4.) == CQR_SUCCESS);
  double norm;
  CHECK(CQRNorm(&norm, c) == CQR_SUCCESS && norm == 5.);
  CHECK(CQRFreeQuaternion(&c) == CQR_SUCCESS);
  return 0;
}
