#include <cqrlib.h>
#include <math.h>
#include <stdio.h>

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                        \
    }                                                                  \
  } while (0)

#define NEAR(a, b) (fabs((a) - (b)) < 1e-12)

int main(void) {
  CQRQuaternionHandle a, b, p, r, n;
  double normsq, norm;
  double axis[3] = {0., 0., 1.};
  double v[3] = {1., 0., 0.};
  double w[3];
  double pi = 3.14159265358979323846;

  CHECK(CQRCreateQuaternion(&a, 1., 2., 3., 4.) == CQR_SUCCESS);
  CHECK(CQRCreateQuaternion(&b, 5., 6., 7., 8.) == CQR_SUCCESS);
  CHECK(CQRCreateEmptyQuaternion(&p) == CQR_SUCCESS);
  CHECK(CQRCreateEmptyQuaternion(&r) == CQR_SUCCESS);

  CHECK(CQRMultiply(p, a, b) == CQR_SUCCESS);
  CHECK(p->w == -60. && p->x == 12. && p->y == 30. && p->z == 24.);

  CHECK(CQRNormsq(&normsq, a) == CQR_SUCCESS && normsq == 30.);
  CHECK(CQRCreateQuaternion(&n, 1., 2., 2., 4.) == CQR_SUCCESS);
  CHECK(CQRNorm(&norm, n) == CQR_SUCCESS && norm == 5.);

  /* A quarter turn about +z takes +x to +y. */
  CHECK(CQRAxis2Quaternion(r, axis, pi / 2.) == CQR_SUCCESS);
  CHECK(NEAR(r->w, sqrt(0.5)) && NEAR(r->x, 0.) && NEAR(r->y, 0.) &&
        NEAR(r->z, sqrt(0.5)));
  CHECK(CQRRotateByQuaternion(w, r, v) == CQR_SUCCESS);
  CHECK(NEAR(w[0], 0.) && NEAR(w[1], 1.) && NEAR(w[2], 0.));

  /* The zero axis is rejected. */
  axis[2] = 0.;
  CHECK(CQRAxis2Quaternion(r, axis, 1.) == CQR_BAD_ARGUMENT);

  CHECK(CQRFreeQuaternion(&a) == CQR_SUCCESS);
  CHECK(CQRFreeQuaternion(&b) == CQR_SUCCESS);
  CHECK(CQRFreeQuaternion(&p) == CQR_SUCCESS);
  CHECK(CQRFreeQuaternion(&r) == CQR_SUCCESS);
  CHECK(CQRFreeQuaternion(&n) == CQR_SUCCESS);
  return 0;
}
