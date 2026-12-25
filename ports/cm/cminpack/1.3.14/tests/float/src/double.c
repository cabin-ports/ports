/* The bare name stays the double library while the features are on. */
#include "fit.h"

int main(void)
{
  return sizeof(real) != sizeof(double) || fit(lmdif1, dpmpar, DBL_EPSILON, 1e-6L);
}
