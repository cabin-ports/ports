#include <lo/lo.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c);   \
      return 1;                                                               \
    }                                                                         \
  } while (0)

int main(void) {
  /* It opens no socket. */
  char buf[256];
  char ver[32];
  int major, minor, lt_major, lt_minor, lt_bug;
  size_t size;
  lo_message m, d;
  lo_arg **argv;
  int result;
  char types[] = "is";
  static const unsigned char expect[20] = {
      '/', 't', 'e', 's', 't', 0, 0, 0, ',', 'i', 's', 0,
      0,   0,   0,   42,  'h', 'i', 0,  0};

  lo_version(ver, sizeof ver, &major, &minor, NULL, 0, &lt_major,
             &lt_minor, &lt_bug);
  CHECK(strcmp(ver, "0.36") == 0);
  CHECK(major == 0 && minor == 36);
  CHECK(lt_major == 7 && lt_minor == 7 && lt_bug == 1);

  /* Message building and exact wire bytes. */
  m = lo_message_new();
  CHECK(lo_message_add(m, "is", 42, "hi") == 0);
  CHECK(lo_message_get_argc(m) == 2);
  CHECK(strcmp(lo_message_get_types(m), types) == 0);
  CHECK(lo_message_length(m, "/test") == 20);
  size = sizeof buf;
  CHECK(lo_message_serialise(m, "/test", buf, &size) == buf);
  CHECK(size == 20 && memcmp(buf, expect, 20) == 0);
  CHECK(strcmp(lo_get_path(buf, (ssize_t)size), "/test") == 0);

  d = lo_message_deserialise(buf, size, &result);
  CHECK(d != NULL && result == 0);
  CHECK(lo_message_get_argc(d) == 2);
  argv = lo_message_get_argv(d);
  CHECK(argv[0]->i == 42 && strcmp(&argv[1]->s, "hi") == 0);
  lo_message_free(d);
  lo_message_free(m);

  /* Every argument type survives a round trip. */
  {
    uint8_t midi[4] = {1, 2, 3, 4};
    unsigned char data[3] = {9, 8, 7};
    lo_blob b = lo_blob_new(3, data);
    lo_timetag tt = {0x1234, 0x5678};
    m = lo_message_new();
    CHECK(lo_message_add_float(m, 1.5f) == 0);
    CHECK(lo_message_add_double(m, 2.5) == 0);
    CHECK(lo_message_add_int64(m, 1234567890123LL) == 0);
    CHECK(lo_message_add_char(m, 'x') == 0);
    CHECK(lo_message_add_symbol(m, "sym") == 0);
    CHECK(lo_message_add_midi(m, midi) == 0);
    CHECK(lo_message_add_blob(m, b) == 0);
    CHECK(lo_message_add_timetag(m, tt) == 0);
    CHECK(lo_message_add_true(m) == 0);
    CHECK(lo_message_add_false(m) == 0);
    CHECK(lo_message_add_nil(m) == 0);
    CHECK(lo_message_add_infinitum(m) == 0);
    CHECK(strcmp(lo_message_get_types(m), "fdhcSmbtTFNI") == 0);
    size = sizeof buf;
    CHECK(lo_message_serialise(m, "/all", buf, &size) == buf);
    d = lo_message_deserialise(buf, size, &result);
    CHECK(d != NULL && result == 0);
    argv = lo_message_get_argv(d);
    CHECK(argv[0]->f == 1.5f && argv[1]->d == 2.5);
    CHECK(argv[2]->h == 1234567890123LL && argv[3]->c == 'x');
    CHECK(strcmp(&argv[4]->S, "sym") == 0);
    CHECK(memcmp(argv[5]->m, midi, 4) == 0);
    CHECK(lo_blob_datasize((lo_blob)argv[6]) == 3);
    CHECK(memcmp(lo_blob_dataptr((lo_blob)argv[6]), data, 3) == 0);
    CHECK(argv[7]->t.sec == 0x1234 && argv[7]->t.frac == 0x5678);
    lo_message_free(d);
    lo_message_free(m);
    lo_blob_free(b);
  }

  /* Padding and sizes. */
  CHECK(lo_strsize("abc") == 4 && lo_strsize("abcd") == 8);
  CHECK(lo_arg_size(LO_INT32, NULL) == 4 && lo_arg_size(LO_DOUBLE, NULL) == 8);
  {
    lo_blob b = lo_blob_new(3, "abc");
    CHECK(lo_blobsize(b) == 8);
    lo_blob_free(b);
  }
  {
    lo_arg a, out;
    a.i = 7;
    CHECK(lo_coerce(LO_DOUBLE, &out, LO_INT32, &a) == 1 && out.d == 7.0);
  }

  /* Bundle with exact bytes. */
  {
    static const unsigned char bexpect[32] = {
        '#', 'b', 'u', 'n', 'd', 'l', 'e', 0,   0,   0, 0x12, 0x34, 0,
        0,   0x56, 0x78, 0,  0,   0,   12,  '/', 'a', 0, 0,    ',', 'i',
        0,   0,   0,   0,   0,   1};
    lo_timetag tt = {0x1234, 0x5678};
    lo_bundle b = lo_bundle_new(tt);
    const char *path;
    m = lo_message_new();
    lo_message_add_int32(m, 1);
    CHECK(lo_bundle_add_message(b, "/a", m) == 0);
    CHECK(lo_bundle_count(b) == 1);
    CHECK(lo_bundle_length(b) == 32);
    CHECK(lo_bundle_get_message(b, 0, &path) == m);
    CHECK(strcmp(path, "/a") == 0);
    size = sizeof buf;
    CHECK(lo_bundle_serialise(b, buf, &size) == buf);
    CHECK(size == 32 && memcmp(buf, bexpect, 32) == 0);
    lo_bundle_free_recursive(b);
  }

  /* Pattern matching and timetag arithmetic. */
  CHECK(lo_pattern_match("/foo/bar", "/foo/*") == 1);
  CHECK(lo_pattern_match("/foo/baz", "/foo/{bar,baz}") == 1);
  CHECK(lo_pattern_match("/foo/bar", "/foo/ba?") == 1);
  CHECK(lo_pattern_match("/foo/qux", "/foo/ba?") == 0);
  CHECK(lo_string_contains_pattern("/foo/[a-c]"));
  CHECK(!lo_string_contains_pattern("/foo/bar"));
  {
    lo_timetag a = {5, 0x80000000u}, b = {3, 0};
    double d = lo_timetag_diff(a, b) - 2.5;
    CHECK(lo_timetag_diff(b, b) == 0.0);
    CHECK(d > -1e-9 && d < 1e-9); /* the fraction scale is approximate */
  }

  /* Addresses and URLs are parsed without resolving them. */
  {
    char *s = lo_url_get_protocol("osc.tcp://localhost:7770/path");
    char *p = lo_url_get_port("osc.tcp://localhost:7770/path");
    char *h = lo_url_get_hostname("osc.tcp://localhost:7770/path");
    char *q = lo_url_get_path("osc.tcp://localhost:7770/path");
    CHECK(strcmp(s, "tcp") == 0 && strcmp(p, "7770") == 0);
    CHECK(strcmp(h, "localhost") == 0 && strcmp(q, "/path") == 0);
    CHECK(lo_url_get_protocol_id("osc.tcp://localhost:7770/") == LO_TCP);
    free(s);
    free(p);
    free(h);
    free(q);
  }
  {
    lo_address a = lo_address_new("localhost", "7770");
    char *u = lo_address_get_url(a);
    CHECK(strcmp(lo_address_get_hostname(a), "localhost") == 0);
    CHECK(strcmp(lo_address_get_port(a), "7770") == 0);
    CHECK(lo_address_get_protocol(a) == LO_UDP);
    CHECK(strcmp(u, "osc.udp://localhost:7770/") == 0);
    free(u);
    lo_address_free(a);
  }

  puts("ok");
  return 0;
}
