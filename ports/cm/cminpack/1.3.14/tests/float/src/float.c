#include "fit.h"

int main(void)
{
  return sizeof(real) != sizeof(float) || fit(slmdif1, sdpmpar, FLT_EPSILON, 1e-2L);
}
