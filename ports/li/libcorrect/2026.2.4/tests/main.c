#include <correct.h>
#if defined(__x86_64__) && !defined(_WIN32)
#include <correct-sse.h>
#define HAVE_SSE_API 1
#endif

#include <stdio.h>
#include <string.h>

#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                           \
    }                                                     \
  } while (0)

int main(void) {
  uint8_t msg[223], enc[255], out[255];
  for (int i = 0; i < 223; i++) msg[i] = (uint8_t)(i * 7 + 3);

  correct_reed_solomon *rs =
      correct_reed_solomon_create(correct_rs_primitive_polynomial_ccsds, 1, 1, 32);
  CHECK(rs);
  CHECK(correct_reed_solomon_encode(rs, msg, 223, enc) == 255);
  CHECK(memcmp(enc, msg, 223) == 0);
  for (int k = 0; k < 16; k++) enc[5 * k] ^= 0x5A;  // 16 = 32 / 2 errors
  CHECK(correct_reed_solomon_decode(rs, enc, 255, out) == 223);
  CHECK(memcmp(out, msg, 223) == 0);
  correct_reed_solomon_destroy(rs);

  uint8_t cenc[66], cout[32];
  correct_convolutional *conv =
      correct_convolutional_create(2, 7, correct_conv_r12_7_polynomial);
  CHECK(conv);
  CHECK(correct_convolutional_encode_len(conv, 32) == 528);
  CHECK(correct_convolutional_encode(conv, msg, 32, cenc) == 528);
  uint8_t clean[66];
  memcpy(clean, cenc, sizeof clean);
  cenc[10] ^= 0x01;
  cenc[25] ^= 0x10;
  cenc[40] ^= 0x80;
  cenc[55] ^= 0x04;
  CHECK(correct_convolutional_decode(conv, cenc, 528, cout) == 32);
  CHECK(memcmp(cout, msg, 32) == 0);
  correct_convolutional_destroy(conv);

#ifdef HAVE_SSE_API
  if (__builtin_cpu_supports("sse4.1")) {
    uint8_t sout[32], senc[66];
    correct_convolutional_sse *sc =
        correct_convolutional_sse_create(2, 7, correct_conv_r12_7_polynomial);
    CHECK(sc);
    CHECK(correct_convolutional_sse_encode(sc, msg, 32, senc) == 528);
    CHECK(memcmp(senc, clean, sizeof clean) == 0);  // same code as the portable encoder
    senc[10] ^= 0x01;
    senc[40] ^= 0x80;
    CHECK(correct_convolutional_sse_decode(sc, senc, 528, sout) == 32);
    CHECK(memcmp(sout, msg, 32) == 0);
    correct_convolutional_sse_destroy(sc);
  }
#endif
  return 0;
}
