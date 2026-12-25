/* cminpackld computes in long double, in its precision and in its range. */
#include <cminpack.h>
#include <minpack.h>

#include <float.h>
#include <math.h>
#include <stdio.h>

/* y = 3 exp(-t / 2) + 1 at t = 0, 1, ..., 9, fitted for its three constants. */
static int model(void *p, int m, int n, const long double *x, long double *fvec, int iflag)
{
  int i;
  (void)p;
  (void)n;
  (void)iflag;
  for (i = 0; i < m; ++i)
    fvec[i] = 3 * expl(-i / 2.0L) + 1 - (x[0] * expl(-x[1] * i) + x[2]);
  return 0;
}

int main(void)
{
  /* The squares of these overflow, and double cannot hold them at all. */
  const long double far[2] = {3e3000L, 4e3000L};
  long double x[3] = {1, 1, 0}, fvec[10], wa[10 * 3 + 5 * 3 + 10];
  int iwa[3];
  int info;

  if (sizeof(__cminpack_real__) != sizeof(long double) || lddpmpar(1) != LDBL_EPSILON) {
    fprintf(stderr, "FAIL: the precision is %Lg, want %Lg\n", lddpmpar(1), LDBL_EPSILON);
    return 1;
  }
  /* These comparisons are written so that a NaN fails. */
  if (!(fabsl(ldenorm(2, far) / 5e3000L - 1) <= 1e-17L)) {
    fprintf(stderr, "FAIL: the norm is %.20Lg, want 5e3000\n", ldenorm(2, far));
    return 1;
  }
  info = ldlmdif1(model, NULL, 10, 3, x, fvec, sqrtl(LDBL_EPSILON), iwa, wa,
                  (int)(sizeof wa / sizeof wa[0]));
  if (info < 1 || info > 3 || !(fabsl(x[0] - 3) <= 1e-7L) || !(fabsl(x[1] - 0.5L) <= 1e-7L) ||
      !(fabsl(x[2] - 1) <= 1e-7L)) {
    fprintf(stderr, "FAIL: info %d, x %.20Lg %.20Lg %.20Lg\n", info, x[0], x[1], x[2]);
    return 1;
  }
  return 0;
}
