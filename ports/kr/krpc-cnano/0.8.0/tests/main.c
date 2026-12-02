/* Encodes values with the kRPC client's encoders and compares the bytes with
   ones worked out by hand from the protobuf wire format: a varint is seven
   bits per byte, low group first, high bit set on all but the last; a signed
   integer is zigzag-mapped first (n >= 0 -> 2n, n < 0 -> -2n - 1); a double
   is its IEEE 754 bits, little endian; a string is a varint length, then its
   bytes.  It decodes them back, checks the encoded sizes, and round-trips a
   server settings value, whose encoding the generated services/krpc.h
   builds, through the Tuple of items kRPC sends over the wire. */
#include <krpc_cnano.h>
#include <krpc_cnano/services/krpc.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                           \
    }                                                       \
  } while (0)

static uint8_t buf[64];
static pb_ostream_t out;

static void begin(void) {
  memset(buf, 0, sizeof buf);
  out = pb_ostream_from_buffer(buf, sizeof buf);
}

static void expect(const uint8_t* bytes, size_t n) {
  CHECK(out.bytes_written == n);
  CHECK(memcmp(buf, bytes, n) == 0);
}

int main(void) {
  /* 300 = 0b10_0101100: groups 0101100 (0x2C) | 0x80 = 0xAC, then 0x02. */
  const uint8_t u300[] = {0xAC, 0x02};
  begin();
  CHECK(krpc_encode_uint32(&out, 300) == KRPC_OK);
  expect(u300, sizeof u300);
  {
    pb_istream_t in = pb_istream_from_buffer(u300, sizeof u300);
    uint32_t v = 0;
    CHECK(krpc_decode_uint32(&in, &v) == KRPC_OK);
    CHECK(v == 300);
  }

  /* "kRPC": length 4, then 'k' 'R' 'P' 'C'. */
  const uint8_t str[] = {0x04, 'k', 'R', 'P', 'C'};
  begin();
  CHECK(krpc_encode_string(&out, "kRPC") == KRPC_OK);
  expect(str, sizeof str);
  {
    pb_istream_t in = pb_istream_from_buffer(str, sizeof str);
    char space[8];
    char* v = space;
    CHECK(krpc_decode_string(&in, &v) == KRPC_OK);
    CHECK(v == space && strcmp(v, "kRPC") == 0);
  }

  /* 1.5 = 0x3FF8000000000000, written least significant byte first. */
  const uint8_t dbl[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x3F};
  begin();
  CHECK(krpc_encode_double(&out, 1.5) == KRPC_OK);
  expect(dbl, sizeof dbl);
  {
    pb_istream_t in = pb_istream_from_buffer(dbl, sizeof dbl);
    double v = 0;
    CHECK(krpc_decode_double(&in, &v) == KRPC_OK);
    CHECK(v == 1.5);
  }

  /* true is the varint 1. */
  const uint8_t yes[] = {0x01};
  begin();
  CHECK(krpc_encode_bool(&out, true) == KRPC_OK);
  expect(yes, sizeof yes);
  {
    pb_istream_t in = pb_istream_from_buffer(yes, sizeof yes);
    bool v = false;
    CHECK(krpc_decode_bool(&in, &v) == KRPC_OK);
    CHECK(v);
  }

  /* -150 zigzags to 2 * 150 - 1 = 299 = 0b10_0101011: 0x2B | 0x80 = 0xAB, 0x02. */
  const uint8_t neg[] = {0xAB, 0x02};
  begin();
  CHECK(krpc_encode_int32(&out, -150) == KRPC_OK);
  expect(neg, sizeof neg);
  {
    pb_istream_t in = pb_istream_from_buffer(neg, sizeof neg);
    int32_t v = 0;
    CHECK(krpc_decode_int32(&in, &v) == KRPC_OK);
    CHECK(v == -150);
  }
  begin();
  CHECK(krpc_encode_int64(&out, -150) == KRPC_OK);
  expect(neg, sizeof neg);

  size_t size = 0;
  CHECK(krpc_encode_size_uint32(&size, 300) == KRPC_OK && size == 2);
  CHECK(krpc_encode_size_string(&size, "kRPC") == KRPC_OK && size == 5);
  CHECK(krpc_encode_size_double(&size, 1.5) == KRPC_OK && size == 8);
  CHECK(krpc_encode_size_bool(&size, true) == KRPC_OK && size == 1);
  CHECK(krpc_encode_size_int32(&size, -150) == KRPC_OK && size == 2);

  /* Five tuple items, each tag 0x0A (field 1, length-delimited), length 1,
     and the value: true, 60, 100, 5 and 2. */
  const uint8_t settings[] = {0x0A, 0x01, 0x01, 0x0A, 0x01, 0x3C, 0x0A, 0x01,
                              0x64, 0x0A, 0x01, 0x05, 0x0A, 0x01, 0x02};
  krpc_KRPC_ServerSettings_t s = {true, 60, 100, 5, 2};
  begin();
  CHECK(krpc_encode_KRPC_ServerSettings(&out, &s) == KRPC_OK);
  expect(settings, sizeof settings);
  {
    pb_istream_t in = pb_istream_from_buffer(settings, sizeof settings);
    krpc_KRPC_ServerSettings_t d;
    memset(&d, 0, sizeof d);
    CHECK(krpc_decode_KRPC_ServerSettings(&in, &d) == KRPC_OK);
    CHECK(d.adaptive_rate_control && d.target_frame_rate == 60 && d.max_time_per_frame == 100 &&
          d.max_call_wait == 5 && d.tick_hold_timeout == 2);
  }

  if (failures) return 1;
  puts("ok");
  return 0;
}
