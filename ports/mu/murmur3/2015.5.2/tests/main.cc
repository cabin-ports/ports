/* Hashes upstream's test.c inputs with the three functions and checks the
 * digests word by word. */
#include <murmur3.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failed;

static void check(const char* what, int ok) {
  if (!ok) {
    fprintf(stderr, "murmur3 C++ test failed: %s\n", what);
    failed = 1;
  }
}

static void x86_128(const char* s, uint32_t seed, const uint32_t want[4], const char* what) {
  uint32_t h[4];
  MurmurHash3_x86_128(s, (int)strlen(s), seed, h);
  check(what, memcmp(h, want, sizeof h) == 0);
}

static void x64_128(const char* s, uint32_t seed, const uint32_t want[4], const char* what) {
  uint64_t h[2]; /* the function stores two 64-bit words */
  MurmurHash3_x64_128(s, (int)strlen(s), seed, h);
  check(what, memcmp(h, want, sizeof h) == 0);
}

int main(void) {
  const char* x28 = "xxxxxxxxxxxxxxxxxxxxxxxxxxxx";
  uint32_t h;

  MurmurHash3_x86_32("Hello, world!", 13, 1234, &h);
  check("x86_32 seed 1234", h == 0xfaf6cdb3u);
  MurmurHash3_x86_32("Hello, world!", 13, 4321, &h);
  check("x86_32 seed 4321", h == 0xbf505788u);
  MurmurHash3_x86_32(x28, 28, 1234, &h);
  check("x86_32 28 bytes", h == 0x8905ac28u);
  MurmurHash3_x86_32("", 0, 1234, &h);
  check("x86_32 empty", h == 0x0f2cc00bu);

  {
    static const uint32_t a[4] = {0x61c9129eu, 0x5a1aacd7u, 0xa4162162u, 0x9e37c886u};
    static const uint32_t b[4] = {0xd5fbdcb3u, 0xc26c4193u, 0x045880c5u, 0xa7170f0fu};
    static const uint32_t c[4] = {0x5e40bab2u, 0x78825a16u, 0x4cf929d3u, 0x1fec6047u};
    static const uint32_t d[4] = {0xfedc5245u, 0x26f3e799u, 0x26f3e799u, 0x26f3e799u};
    x86_128("Hello, world!", 123, a, "x86_128 seed 123");
    x86_128("Hello, world!", 321, b, "x86_128 seed 321");
    x86_128(x28, 123, c, "x86_128 28 bytes");
    x86_128("", 123, d, "x86_128 empty");
  }
  {
    static const uint32_t a[4] = {0x8743acadu, 0x421c8c73u, 0xd373c3f5u, 0xf19732fdu};
    static const uint32_t b[4] = {0xf86d4004u, 0xca47f42bu, 0xb9546c79u, 0x79200aeeu};
    static const uint32_t c[4] = {0xbecf7e04u, 0xdbcf7463u, 0x7751664eu, 0xf66e73e0u};
    static const uint32_t d[4] = {0x4cd95970u, 0x81679d1au, 0xbd92f878u, 0x4bace33du};
    x64_128("Hello, world!", 123, a, "x64_128 seed 123");
    x64_128("Hello, world!", 321, b, "x64_128 seed 321");
    x64_128(x28, 123, c, "x64_128 28 bytes");
    x64_128("", 123, d, "x64_128 empty");
  }

  if (!failed) puts("murmur3 C++ test passed");
  return failed;
}
