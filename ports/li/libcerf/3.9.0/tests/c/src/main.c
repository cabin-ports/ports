/* The C library cerf against reference values and tolerances from
 * upstream's tests: test/realtest.c:107, :116 (erfcx, erfi),
 * test/voigttest.c:42, :49 (voigt), test/cerftest.c:36-37, :52-53, :128-129
 * (cerf, cerfc), test/wofztest.c:76-77, :101-103 (w_of_z),
 * test/auto_test_cheb_imwofx.c:388 (im_w_of_x) and
 * test/auto_test_cheb_voigt_hwhm.c:612 (voigt_hwhm). */
#include <cerf.h>

#include <complex.h>
#include <math.h>
#include <stdio.h>

static const double eps = 1.11022302462515654042e-16; /* 2^-53, as test/testtool.h */
static int failures = 0;

static void rtest(const char *what, double got, double want, double limit) {
  const double err = fabs(got - want) / fabs(want);
  if (!(err <= limit)) {
    fprintf(stderr, "FAIL %s: got %.17g, want %.17g (relative error %g > %g)\n", what, got, want,
            err, limit);
    ++failures;
  }
}

static void ztest(const char *what, double complex got, double re, double im, double abs_limit,
                  double component_limit) {
  const double complex want = re + im * I;
  double err;
  rtest(what, creal(got), re, component_limit);
  rtest(what, cimag(got), im, component_limit);
  err = cabs(got - want) / cabs(want);
  if (!(err <= abs_limit)) {
    fprintf(stderr, "FAIL %s: |got - want| / |want| = %g > %g\n", what, err, abs_limit);
    ++failures;
  }
}

int main(void) {
  rtest("erfcx(-1.37)", erfcx(-1.37), 1.27222211895517727243e+01, 4 * eps);
  rtest("erfi(1.37)", erfi(1.37), 3.42638451984998182454e+00, 4 * eps);
  rtest("voigt(0, .5, .5)", voigt(0, .5, .5), .4174185610407353782, 1e-15);
  rtest("voigt(1, .2, 5)", voigt(1, .2, 5), 6.1133997199162184e-02, 1e-15);
  rtest("im_w_of_x(1)", im_w_of_x(1.0), 0x1.36dd5ff434d34p-1, 4.27 * eps);
  rtest("voigt_hwhm(1, 1)", voigt_hwhm(1.0, 1.0), 0x1.ccf2038d05ef9p+0, 6.40 * eps);

  ztest("cerf(1+2i)", cerf(1.0 + 2.0 * I), -0.5366435657785650339917955593141927494421,
        -5.049143703447034669543036958614140565553, 4.0e-15, 2.6e-14);
  ztest("cerfc(1+2i)", cerfc(1.0 + 2.0 * I), 1.536643565778565033991795559314192749442,
        5.049143703447034669543036958614140565553, 4.0e-15, 2.6e-14);
  ztest("w_of_z(-1+i)", w_of_z(-1.0 + 1.0 * I), 0.30474420525691259245713884106959496013413834051768,
        -0.20821893820283162728743734725471561394145872072738, 3.4e-16, 1.0e-14);

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("libcerf C: all checks passed");
  return 0;
}
