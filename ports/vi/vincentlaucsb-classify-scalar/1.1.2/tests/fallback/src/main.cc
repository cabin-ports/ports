#define CLASSIFY_SCALAR_USE_STD_FLOAT_FROM_CHARS 0
#include <classify_scalar.hpp>

int main() {
  return classify_scalar::classify_scalar("100e-309") == classify_scalar::scalar_bigfloat
             ? 0
             : 1;
}
