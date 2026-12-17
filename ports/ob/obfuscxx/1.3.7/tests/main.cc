#include <obfuscxx/obfuscxx.h>

int main() {
  obfxx(int) value{100};
  if (value.get() != 100) return 1;

  const obfxx(int) divisor{2};
  value = value / divisor;
  return value.get() == 50 ? 0 : 2;
}
