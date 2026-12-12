#include <msgpack.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__,    \
              #cond);                                                      \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

/* The MessagePack encoding of the array main() packs: every multi-byte
   value is big endian on the wire. */
static const unsigned char expected[] = {
    0x9d,                                                 /* array of 13 */
    0xcd, 0x01, 0x2c,                                     /* uint16 300 */
    0xce, 0x00, 0x01, 0x11, 0x70,                         /* uint32 70000 */
    0xcf, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, /* uint64 */
    0xd1, 0xfe, 0xd4,                                     /* int16 -300 */
    0xd3, 0xff, 0xff, 0xff, 0xfe, 0xd5, 0xfa, 0x0e, 0x00, /* -5000000000 */
    0xcb, 0x3f, 0xf8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, /* double 1.5 */
    0xca, 0x3e, 0x80, 0x00, 0x00,                         /* float 0.25 */
    0xc3,                                                 /* true */
    0xc0,                                                 /* nil */
    0xa7, 'e', 'x', 'a', 'm', 'p', 'l', 'e',              /* str */
    0x81, 0xa1, 'a', 0x01,                                /* {"a": 1} */
    0xc4, 0x03, 0x01, 0x02, 0x03,                         /* bin */
    0xd7, 0xff, 0x00, 0x00, 0x07, 0xd0, 0x00, 0x00, 0x00, 0x01, /* 1 s 500 ns */
};

int main(void) {
  msgpack_sbuffer sbuf;
  msgpack_packer pk;
  msgpack_timestamp ts = {1, 500};
  msgpack_timestamp ts_out;
  static const char bin[] = {1, 2, 3};
  msgpack_unpacked u;
  msgpack_object* a;
  size_t off = 0;

  msgpack_sbuffer_init(&sbuf);
  msgpack_packer_init(&pk, &sbuf, msgpack_sbuffer_write);
  CHECK(msgpack_pack_array(&pk, 13) == 0);
  CHECK(msgpack_pack_uint16(&pk, 300) == 0);
  CHECK(msgpack_pack_uint32(&pk, 70000) == 0);
  CHECK(msgpack_pack_uint64(&pk, 0x0102030405060708ULL) == 0);
  CHECK(msgpack_pack_int16(&pk, -300) == 0);
  CHECK(msgpack_pack_int64(&pk, -5000000000LL) == 0);
  CHECK(msgpack_pack_double(&pk, 1.5) == 0);
  CHECK(msgpack_pack_float(&pk, 0.25f) == 0);
  CHECK(msgpack_pack_true(&pk) == 0);
  CHECK(msgpack_pack_nil(&pk) == 0);
  CHECK(msgpack_pack_str_with_body(&pk, "example", 7) == 0);
  CHECK(msgpack_pack_map(&pk, 1) == 0);
  CHECK(msgpack_pack_str_with_body(&pk, "a", 1) == 0);
  CHECK(msgpack_pack_uint8(&pk, 1) == 0);
  CHECK(msgpack_pack_bin_with_body(&pk, bin, sizeof bin) == 0);
  CHECK(msgpack_pack_timestamp(&pk, &ts) == 0);

  CHECK(sbuf.size == sizeof expected);
  CHECK(sbuf.size == sizeof expected &&
        memcmp(sbuf.data, expected, sizeof expected) == 0);

  msgpack_unpacked_init(&u);
  CHECK(msgpack_unpack_next(&u, sbuf.data, sbuf.size, &off) ==
        MSGPACK_UNPACK_SUCCESS);
  CHECK(off == sizeof expected);
  CHECK(u.data.type == MSGPACK_OBJECT_ARRAY && u.data.via.array.size == 13);
  if (u.data.type == MSGPACK_OBJECT_ARRAY && u.data.via.array.size == 13) {
    a = u.data.via.array.ptr;
    CHECK(a[0].type == MSGPACK_OBJECT_POSITIVE_INTEGER && a[0].via.u64 == 300);
    CHECK(a[1].type == MSGPACK_OBJECT_POSITIVE_INTEGER &&
          a[1].via.u64 == 70000);
    CHECK(a[2].type == MSGPACK_OBJECT_POSITIVE_INTEGER &&
          a[2].via.u64 == 0x0102030405060708ULL);
    CHECK(a[3].type == MSGPACK_OBJECT_NEGATIVE_INTEGER && a[3].via.i64 == -300);
    CHECK(a[4].type == MSGPACK_OBJECT_NEGATIVE_INTEGER &&
          a[4].via.i64 == -5000000000LL);
    CHECK(a[5].type == MSGPACK_OBJECT_FLOAT64 && a[5].via.f64 == 1.5);
    CHECK(a[6].type == MSGPACK_OBJECT_FLOAT32 && a[6].via.f64 == 0.25);
    CHECK(a[7].type == MSGPACK_OBJECT_BOOLEAN && a[7].via.boolean);
    CHECK(a[8].type == MSGPACK_OBJECT_NIL);
    CHECK(a[9].type == MSGPACK_OBJECT_STR && a[9].via.str.size == 7 &&
          memcmp(a[9].via.str.ptr, "example", 7) == 0);
    CHECK(a[10].type == MSGPACK_OBJECT_MAP && a[10].via.map.size == 1 &&
          a[10].via.map.ptr[0].key.type == MSGPACK_OBJECT_STR &&
          a[10].via.map.ptr[0].key.via.str.size == 1 &&
          a[10].via.map.ptr[0].key.via.str.ptr[0] == 'a' &&
          a[10].via.map.ptr[0].val.via.u64 == 1);
    CHECK(a[11].type == MSGPACK_OBJECT_BIN && a[11].via.bin.size == 3 &&
          memcmp(a[11].via.bin.ptr, bin, 3) == 0);
    CHECK(a[12].type == MSGPACK_OBJECT_EXT && a[12].via.ext.type == -1 &&
          a[12].via.ext.size == 8);
    CHECK(msgpack_object_to_timestamp(&a[12], &ts_out));
    CHECK(ts_out.tv_sec == 1 && ts_out.tv_nsec == 500);
  }
  msgpack_unpacked_destroy(&u);

  /* A truncated message asks for more input; 0xc1 is never used. */
  msgpack_unpacked_init(&u);
  off = 0;
  CHECK(msgpack_unpack_next(&u, sbuf.data, sbuf.size - 1, &off) ==
        MSGPACK_UNPACK_CONTINUE);
  off = 0;
  CHECK(msgpack_unpack_next(&u, "\xc1", 1, &off) == MSGPACK_UNPACK_PARSE_ERROR);
  msgpack_unpacked_destroy(&u);
  msgpack_sbuffer_destroy(&sbuf);

  CHECK(strcmp(msgpack_version(), "7.0.2") == 0);
  CHECK(msgpack_version_major() == 7 && msgpack_version_minor() == 0 &&
        msgpack_version_revision() == 2);

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("msgpack-c C consumer: ok");
  return 0;
}
