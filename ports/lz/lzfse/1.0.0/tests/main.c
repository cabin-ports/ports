#include <lzfse.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                        \
  do {                                                                  \
    if (!(c)) {                                                         \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                         \
    }                                                                   \
  } while (0)

enum { kBig = 100000 };
static uint8_t src[kBig], enc[kBig * 2], dec[kBig * 2];

/* Encode, check the stream header, decode and compare. */
static int roundtrip(size_t n, const char *magic, size_t *enc_size) {
  size_t e = lzfse_encode_buffer(enc, sizeof enc, src, n, NULL);
  CHECK(e > 0);
  CHECK(memcmp(enc, magic, 4) == 0);
  CHECK(memcmp(enc + e - 4, "bvx$", 4) == 0);
  CHECK(lzfse_decode_buffer(dec, sizeof dec, enc, e, NULL) == n);
  CHECK(memcmp(dec, src, n) == 0);
  *enc_size = e;
  return 0;
}

int main(void) {
  size_t e, i;

  /* Under 8 bytes: stored as an uncompressed block. */
  {
    static const uint8_t want[17] = {'b', 'v', 'x', '-', 5, 0, 0, 0, 'h',
                                     'e', 'l', 'l', 'o', 'b', 'v', 'x', '$'};
    memcpy(src, "hello", 5);
    CHECK(lzfse_encode_buffer(enc, 64, src, 5, NULL) == 17);
    CHECK(memcmp(enc, want, 17) == 0);
    CHECK(lzfse_decode_buffer(dec, 64, enc, 17, NULL) == 5);
    CHECK(memcmp(dec, "hello", 5) == 0);
    /* Too small a destination: encoding reports failure with zero. */
    CHECK(lzfse_encode_buffer(enc, 4, src, 5, NULL) == 0);
  }

  /* Small compressible input: LZVN. */
  memset(src, 'a', 1000);
  CHECK(roundtrip(1000, "bvxn", &e) == 0);
  CHECK(e < 100);
  CHECK(enc[4] == 0xE8 && enc[5] == 0x03 && enc[6] == 0 && enc[7] == 0);

  /* Large compressible input: LZFSE, with explicit scratch buffers. */
  for (i = 0; i < kBig; i++) src[i] = (uint8_t)("lzfse round trip "[i % 17]);
  CHECK(roundtrip(kBig, "bvx2", &e) == 0);
  CHECK(e < kBig / 10);
  {
    static uint8_t es[1 << 20], ds[1 << 20];
    size_t e2;
    CHECK(lzfse_encode_scratch_size() <= sizeof es);
    CHECK(lzfse_decode_scratch_size() <= sizeof ds);
    e2 = lzfse_encode_buffer(enc, sizeof enc, src, kBig, es);
    CHECK(e2 == e);
    memset(dec, 0, kBig);
    CHECK(lzfse_decode_buffer(dec, sizeof dec, enc, e2, ds) == kBig);
    CHECK(memcmp(dec, src, kBig) == 0);
  }

  /* Incompressible input (xorshift bytes) still round-trips. */
  {
    uint32_t x = 2463534242u;
    for (i = 0; i < kBig; i++) {
      x ^= x << 13;
      x ^= x >> 17;
      x ^= x << 5;
      src[i] = (uint8_t)(x >> 24);
    }
    e = lzfse_encode_buffer(enc, sizeof enc, src, kBig, NULL);
    CHECK(e > 0);
    CHECK(lzfse_decode_buffer(dec, sizeof dec, enc, e, NULL) == kBig);
    CHECK(memcmp(dec, src, kBig) == 0);
  }

  /* A truncated destination returns dst_size and the leading bytes. */
  memset(dec, 0, 10);
  CHECK(lzfse_decode_buffer(dec, 10, enc, e, NULL) == 10);
  CHECK(memcmp(dec, src, 10) == 0);
  return 0;
}
