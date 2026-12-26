/* A least-squares fit through lmdif1 in the precision the linked library
 * defines for its consumers.  Each caller names the functions with that
 * precision's prefix, so a missing or wrong define does not compile. */
#include <cminpack.h>
#include <minpack.h>

#include <float.h>
#include <math.h>
#include <stdio.h>

typedef __cminpack_real__ real;

/* y = 3 exp(-t / 2) + 1 at t = 0, 1, ..., 9, fitted for its three constants. */
static int model(void *p, int m, int n, const real *x, real *fvec, int iflag)
{
  int i;
  (void)p;
  (void)n;
  (void)iflag;
  for (i = 0; i < m; ++i)
    fvec[i] = (real)(3 * expl(-i / 2.0L) + 1) - (x[0] * (real)expl(-x[1] * (real)i) + x[2]);
  return 0;
}

static int fit(int (*lmdif1_)(cminpack_func_mn, void *, int, int, real *, real *, real, int *, real *, int),
               real (*dpmpar_)(int), long double epsilon, long double tolerance)
{
  real x[3] = {1, 1, 0}, fvec[10], wa[10 * 3 + 5 * 3 + 10];
  int iwa[3];
  int info;

  if (dpmpar_(1) != (real)epsilon) {
    fprintf(stderr, "FAIL: dpmpar(1) is %Lg, want %Lg\n", (long double)dpmpar_(1), epsilon);
    return 1;
  }
  info = lmdif1_(model, NULL, 10, 3, x, fvec, (real)sqrtl(epsilon), iwa, wa,
                 (int)(sizeof wa / sizeof wa[0]));
  /* Written so that a NaN fails. */
  if (info < 1 || info > 3 || !(fabsl(x[0] - 3.0L) <= tolerance) ||
      !(fabsl(x[1] - 0.5L) <= tolerance) || !(fabsl(x[2] - 1.0L) <= tolerance)) {
    fprintf(stderr, "FAIL: info %d, x %.20Lg %.20Lg %.20Lg\n", info, (long double)x[0],
            (long double)x[1], (long double)x[2]);
    return 1;
  }
  return 0;
}
