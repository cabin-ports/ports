#include <lzokay-c.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                            \
  do {                                                         \
    if (!(cond)) {                                             \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                              \
    }                                                          \
  } while (0)

/* The LZO1X stream of 8 x "Hello, lzokay! " followed by "0123456789". */
static const uint8_t packed[] = {
    0x20, 0x48, 0x65, 0x6c, 0x6c, 0x6f, 0x2c, 0x20, 0x6c, 0x7a, 0x6f,
    0x6b, 0x61, 0x79, 0x21, 0x20, 0x20, 0x48, 0x38, 0x00, 0x07, 0x30,
    0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x11, 0x00,
    0x00};

int main(void) {
  char text[131];
  uint8_t out[130];
  size_t out_len;
  int i;

  text[0] = '\0';
  for (i = 0; i < 8; ++i) strcat(text, "Hello, lzokay! ");
  strcat(text, "0123456789");

  out_len = sizeof out;
  CHECK(lzokay_decompress(packed, sizeof packed, out, &out_len) ==
        EResult_Success);
  CHECK(out_len == 130);
  CHECK(memcmp(out, text, 130) == 0);

  out_len = sizeof out;
  CHECK(lzokay_decompress(packed, sizeof packed - 1, out, &out_len) ==
        EResult_InputOverrun);

  out_len = sizeof out - 1;
  CHECK(lzokay_decompress(packed, sizeof packed, out, &out_len) ==
        EResult_OutputOverrun);

  if (failures == 0) puts("ok");
  return failures != 0;
}
