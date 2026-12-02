#include <math.h>
#include <stdio.h>
#include <string.h>

#include <openfa.h>
#include <openfam.h>
#include <openfaextra.h>

static int failures;

#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      printf("FAIL line %d: %s\n", __LINE__, #cond); \
      failures++; \
    } \
  } while (0)

int main(void) {
  char sign;
  int idmsf[4];
  double djm0, djm, d, theta;

  openfaA2af(4, 2.345, &sign, idmsf);
  CHECK(sign == '+');
  CHECK(idmsf[0] == 134 && idmsf[1] == 21 && idmsf[2] == 30 && idmsf[3] == 9706);

  CHECK(openfaCal2jd(2003, 6, 1, &djm0, &djm) == 0);
  CHECK(djm0 == 2400000.5 && djm == 52791.0);

  CHECK(openfaDat(2003, 6, 1, 0.0, &d) == 0 && d == 32.0);
  CHECK(openfaDat(2017, 9, 1, 0.0, &d) == 0 && d == 37.0);

  theta = openfaGmst06(2400000.5, 53736.0, 2400000.5, 53736.0);
  CHECK(fabs(theta - 1.754174971870091203) < 1e-12);

  CHECK(OpenFA_DPI == 3.141592653589793238462643);
  CHECK(OPENFA_VERSION_MAJOR == 231011 && OPENFA_VERSION_MINOR == 0 &&
        OPENFA_VERSION_PATCH == 3);
  CHECK(strcmp(openfa_getversion(), "231011.0.3") == 0);
  CHECK(strcmp(OPENFA_VERSION_STRING, "231011.0.3") == 0);

  return failures != 0;
}
