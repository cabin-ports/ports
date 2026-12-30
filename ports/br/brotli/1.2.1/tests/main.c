#include <brotli/decode.h>
#include <brotli/encode.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *what) {
  fprintf(stderr, "brotli: %s\n", what);
  return 1;
}

/* Fixed reference streams encoded with Brotli 1.2.0 at quality 11,
   window 22 and BROTLI_MODE_TEXT, without the terminating NUL. */
static const uint8_t kReference[] = {
    0x1b, 0x76, 0x00, 0xf8, 0x1d, 0x07, 0x6e, 0xac, 0xd8, 0xa6, 0x61, 0x26,
    0x7d, 0xa8, 0x40, 0xc6, 0xdc, 0xd8, 0x7e, 0x6b, 0x37, 0x40, 0x25, 0xa4,
    0x6c, 0x09, 0x13, 0x43, 0x14, 0x4f, 0x8b, 0x19, 0xd4, 0x27, 0x38, 0x10,
    0xbe, 0x3e, 0x4e, 0xb8, 0x5b, 0xb5, 0xbe, 0xbd, 0xa6, 0x47, 0xfc, 0x39,
    0xf3, 0x18, 0x56, 0x80, 0x52, 0x31, 0x48, 0xd9, 0xa4, 0x66, 0xd6, 0xc0,
    0x8b, 0x6c, 0xcb, 0x09, 0x0b, 0x69, 0xfc, 0xb6, 0x01,
};
static const char kReferenceText[] =
    "cab-235: 35, 43, 51, 59\n"
    "cab-236: 70, 85, 00, 15\n"
    "cab-237: 05, 27, 49, 71\n"
    "cab-238: 40, 69, 98, 27\n"
    "cab-239: 75, 11, 47, 83";

#define SAMPLE 100000

int main(void) {
  static uint8_t input[SAMPLE];
  static uint8_t compressed[SAMPLE];
  static uint8_t output[SAMPLE + 1];
  uint8_t small[256];
  const uint8_t empty_stream = 0x06;
  size_t small_size = sizeof small;
  size_t compressed_size = sizeof compressed;
  size_t output_size = sizeof output;
  uint32_t seed = 12345;
  size_t i;

  if (BrotliDecoderDecompress(sizeof kReference, kReference, &small_size,
                              small) != BROTLI_DECODER_RESULT_SUCCESS ||
      small_size != sizeof kReferenceText - 1 ||
      memcmp(small, kReferenceText, small_size) != 0)
    return fail("reference stream");

  small_size = sizeof small;
  if (BrotliDecoderDecompress(1, &empty_stream, &small_size, small) !=
          BROTLI_DECODER_RESULT_SUCCESS ||
      small_size != 0)
    return fail("empty stream");

  small_size = sizeof small;
  if (BrotliDecoderDecompress(sizeof kReference - 1, kReference, &small_size,
                              small) == BROTLI_DECODER_RESULT_SUCCESS)
    return fail("truncated stream accepted");

  /* Text-like input: words drawn from a small vocabulary. */
  for (i = 0; i < SAMPLE; ++i) {
    seed = seed * 1103515245u + 12345u;
    input[i] = (i % 7 == 6) ? ' ' : (uint8_t)('a' + (seed >> 16) % 6);
  }
  if (!BrotliEncoderCompress(BROTLI_DEFAULT_QUALITY, BROTLI_DEFAULT_WINDOW,
                             BROTLI_MODE_TEXT, SAMPLE, input, &compressed_size,
                             compressed))
    return fail("compress");
  if (compressed_size >= SAMPLE / 2)
    return fail("compressed size");
  if (BrotliDecoderDecompress(compressed_size, compressed, &output_size,
                              output) != BROTLI_DECODER_RESULT_SUCCESS ||
      output_size != SAMPLE || memcmp(output, input, SAMPLE) != 0)
    return fail("round trip");

  if (BrotliEncoderVersion() != 0x1002001 ||
      BrotliDecoderVersion() != 0x1002001)
    return fail("version");
  return 0;
}
