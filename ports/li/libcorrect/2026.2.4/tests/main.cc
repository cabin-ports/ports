#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" {
#include <correct.h>
}

#define CHECK(c)                                              \
  do {                                                        \
    if (!(c)) {                                               \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                               \
    }                                                         \
  } while (0)

int main() {
  std::uint8_t msg[223], enc[255], out[255];
  for (int i = 0; i < 223; i++) msg[i] = static_cast<std::uint8_t>(i * 7 + 3);

  correct_reed_solomon* rs =
      correct_reed_solomon_create(correct_rs_primitive_polynomial_ccsds, 1, 1, 32);
  CHECK(rs);
  CHECK(correct_reed_solomon_encode(rs, msg, 223, enc) == 255);
  CHECK(std::memcmp(enc, msg, 223) == 0);
  for (int k = 0; k < 16; k++) enc[5 * k] ^= 0x5A;
  CHECK(correct_reed_solomon_decode(rs, enc, 255, out) == 223);
  CHECK(std::memcmp(out, msg, 223) == 0);
  correct_reed_solomon_destroy(rs);
  return 0;
}
