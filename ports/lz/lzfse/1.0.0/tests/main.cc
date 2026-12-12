#include <lzfse.h>

#include <stdint.h>
#include <cstdio>
#include <cstring>
#include <vector>

#define CHECK(c)                                                           \
  do {                                                                     \
    if (!(c)) {                                                            \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                            \
    }                                                                      \
  } while (0)

int main() {
  const size_t n = 100000;
  std::vector<uint8_t> src(n), enc(2 * n), dec(2 * n);

  // Under 8 bytes: stored as an uncompressed block.
  const uint8_t want[17] = {'b', 'v', 'x', '-', 5, 0, 0, 0, 'h',
                            'e', 'l', 'l', 'o', 'b', 'v', 'x', '$'};
  std::memcpy(&src[0], "hello", 5);
  CHECK(lzfse_encode_buffer(&enc[0], 64, &src[0], 5, NULL) == 17);
  CHECK(std::memcmp(&enc[0], want, 17) == 0);
  CHECK(lzfse_decode_buffer(&dec[0], 64, &enc[0], 17, NULL) == 5);
  CHECK(std::memcmp(&dec[0], "hello", 5) == 0);
  CHECK(lzfse_encode_buffer(&enc[0], 4, &src[0], 5, NULL) == 0);

  // Small compressible input: LZVN.
  std::memset(&src[0], 'a', 1000);
  size_t e = lzfse_encode_buffer(&enc[0], enc.size(), &src[0], 1000, NULL);
  CHECK(e > 0 && e < 100);
  CHECK(std::memcmp(&enc[0], "bvxn", 4) == 0);
  CHECK(std::memcmp(&enc[0] + e - 4, "bvx$", 4) == 0);
  CHECK(lzfse_decode_buffer(&dec[0], dec.size(), &enc[0], e, NULL) == 1000);
  CHECK(std::memcmp(&dec[0], &src[0], 1000) == 0);

  // Large compressible input: LZFSE, with explicit scratch buffers.
  for (size_t i = 0; i < n; i++) src[i] = (uint8_t)("lzfse round trip "[i % 17]);
  std::vector<uint8_t> es(lzfse_encode_scratch_size()), ds(lzfse_decode_scratch_size());
  e = lzfse_encode_buffer(&enc[0], enc.size(), &src[0], n, &es[0]);
  CHECK(e > 0 && e < n / 10);
  CHECK(std::memcmp(&enc[0], "bvx2", 4) == 0);
  CHECK(std::memcmp(&enc[0] + e - 4, "bvx$", 4) == 0);
  CHECK(lzfse_decode_buffer(&dec[0], dec.size(), &enc[0], e, &ds[0]) == n);
  CHECK(std::memcmp(&dec[0], &src[0], n) == 0);

  // Incompressible input (xorshift bytes) still round-trips.
  uint32_t x = 2463534242u;
  for (size_t i = 0; i < n; i++) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    src[i] = (uint8_t)(x >> 24);
  }
  e = lzfse_encode_buffer(&enc[0], enc.size(), &src[0], n, NULL);
  CHECK(e > 0);
  CHECK(lzfse_decode_buffer(&dec[0], dec.size(), &enc[0], e, NULL) == n);
  CHECK(std::memcmp(&dec[0], &src[0], n) == 0);

  // A truncated destination returns dst_size and the leading bytes.
  std::memset(&dec[0], 0, 10);
  CHECK(lzfse_decode_buffer(&dec[0], 10, &enc[0], e, NULL) == 10);
  CHECK(std::memcmp(&dec[0], &src[0], 10) == 0);
  return 0;
}
