#include <inflatelib.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                             \
    }                                                       \
  } while (0)

static const unsigned char fixed_hello[] = {0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x07, 0x00};
static const unsigned char stored_hello[] = {0x01, 0x05, 0x00, 0xfa, 0xff, 'h', 'e', 'l', 'l', 'o'};
static const unsigned char bad_block[] = {0x07};

typedef int (*inflate_fn)(inflatelib_stream*);

static int run(inflatelib_stream* s, inflate_fn fn, const unsigned char* in, size_t n,
               char* out, size_t cap) {
  s->next_in = in;
  s->avail_in = n;
  s->next_out = out;
  s->avail_out = cap;
  return fn(s);
}

int main(void) {
  inflatelib_stream s;
  char out[16];

  CHECK(strcmp(inflatelib_version(), "0.3.0") == 0);

  memset(&s, 0, sizeof s);
  CHECK(inflatelib_init(&s) == INFLATELIB_OK);

  memset(out, 0, sizeof out);
  CHECK(run(&s, inflatelib_inflate, fixed_hello, sizeof fixed_hello, out, sizeof out) ==
        INFLATELIB_EOF);
  CHECK(memcmp(out, "hello", 5) == 0);
  CHECK(s.total_in == 7 && s.total_out == 5 && s.avail_in == 0 && s.avail_out == sizeof out - 5);

  s.total_in = s.total_out = 0;
  CHECK(inflatelib_reset(&s) == INFLATELIB_OK);
  memset(out, 0, sizeof out);
  CHECK(run(&s, inflatelib_inflate, stored_hello, sizeof stored_hello, out, sizeof out) ==
        INFLATELIB_EOF);
  CHECK(memcmp(out, "hello", 5) == 0 && s.total_in == 10 && s.total_out == 5);

  s.total_in = s.total_out = 0;
  CHECK(inflatelib_reset(&s) == INFLATELIB_OK);
  memset(out, 0, sizeof out);
  CHECK(run(&s, inflatelib_inflate64, fixed_hello, sizeof fixed_hello, out, sizeof out) ==
        INFLATELIB_EOF);
  CHECK(memcmp(out, "hello", 5) == 0 && s.total_in == 7 && s.total_out == 5);

  CHECK(inflatelib_reset(&s) == INFLATELIB_OK);
  CHECK(run(&s, inflatelib_inflate, bad_block, sizeof bad_block, out, sizeof out) ==
        INFLATELIB_ERROR_DATA);
  CHECK(s.error_msg != NULL && s.error_msg[0] != '\0');

  CHECK(inflatelib_destroy(&s) == INFLATELIB_OK);
  return 0;
}
