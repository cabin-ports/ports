#include <optimus.h>

int main() {
  // 3 * 715827883 = 2^31 + 1, so the inverse search takes just three steps.
  const uint64 prime = 715827883;
  if (Optimus::calcModInverse(prime) != 3) return 1;

  Optimus ids(prime, 0, 12345);
  if (!ids.isValid() || !ids.errorString().empty() || ids.prime() != prime ||
      ids.modInverse() != 3 || ids.random() != 12345)
    return 2;
  if (ids.encode(42) != 12343 || ids.decode(12343) != 42) return 3;

  Optimus supplied(1580030173, 59260789, 1163945558);
  if (!supplied.isValid() || supplied.encode(42) != 907080212) return 4;
  const uint64 values[] = {0, 1, 12345, 2147483647};
  for (uint64 id : values) {
    if (supplied.decode(supplied.encode(id)) != id) return 5;
  }

  Optimus invalid(4, 1, 0);
  if (invalid.isValid() || invalid.errorString().empty()) return 6;
  return 0;
}
