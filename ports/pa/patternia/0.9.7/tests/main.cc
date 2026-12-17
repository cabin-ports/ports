#include <ptn/patternia.hpp>

static int score(int roll) {
  using namespace ptn;
  return match(roll) | on(
      lit(6) >> 10,
      pred([](int n) { return n % 2 == 0; }) >> 5,
      _ >> 0);
}

int main() {
  if (score(6) != 10) return 1;
  if (score(4) != 5) return 2;
  return score(3) == 0 ? 0 : 3;
}
