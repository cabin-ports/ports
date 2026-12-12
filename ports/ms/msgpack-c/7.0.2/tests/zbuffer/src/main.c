#include <msgpack.h>
#include <msgpack/zbuffer.h>

#include <stdio.h>
#include <string.h>
#include <zlib.h>

static int failures = 0;

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__,    \
              #cond);                                                      \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

int main(void) {
  /* [1, "hello"] as MessagePack. */
  static const unsigned char expected[] = {0x92, 0x01, 0xa5, 'h',
                                           'e',  'l',  'l',  'o'};
  msgpack_zbuffer zbuf;
  msgpack_packer pk;
  const char* compressed;
  unsigned char out[64];
  uLongf out_len = sizeof out;

  CHECK(msgpack_zbuffer_init(&zbuf, Z_BEST_COMPRESSION,
                             MSGPACK_ZBUFFER_INIT_SIZE));
  msgpack_packer_init(&pk, &zbuf, msgpack_zbuffer_write);
  CHECK(msgpack_pack_array(&pk, 2) == 0);
  CHECK(msgpack_pack_int(&pk, 1) == 0);
  CHECK(msgpack_pack_str_with_body(&pk, "hello", 5) == 0);
  compressed = msgpack_zbuffer_flush(&zbuf);
  CHECK(compressed != NULL);

  /* The buffer holds a zlib stream that inflates to the packed bytes. */
  CHECK(compressed != NULL &&
        uncompress(out, &out_len, (const Bytef*)msgpack_zbuffer_data(&zbuf),
                   (uLong)msgpack_zbuffer_size(&zbuf)) == Z_OK);
  CHECK(out_len == sizeof expected &&
        memcmp(out, expected, sizeof expected) == 0);
  msgpack_zbuffer_destroy(&zbuf);

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("msgpack-c zbuffer consumer: ok");
  return 0;
}
