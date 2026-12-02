/* Consumer: the checks of main.c through komihash_impl, then the global names
   the header also provides. */
#include <komihash.h>

#include <stdio.h>
#include <string>

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

/* README.md "Test Vectors": a string, or the first len bytes of bulk (the
   bytes 0..255), with its hash under each of two seeds. */
typedef struct {
  const char *str;
  size_t len;
  uint64_t hash;
} vector;

static const vector seed0[] = {
  {"This is a 32-byte testing string", 32, 0x05ad960802903a9dull},
  {"The cat is out of the bag", 25, 0xd15723521d3c37b1ull},
  {"A 16-byte string", 16, 0x467caa28ea3da7a6ull},
  {"The new string", 14, 0xf18e67bc90c43233ull},
  {"7 chars", 7, 0x2c514f6e5dcb11cbull},
  {NULL, 3, 0x7a9717e9eea4be8bull},
  {NULL, 6, 0xa56469564c2ea0ffull},
  {NULL, 8, 0x00b4313a24431306ull},
  {NULL, 12, 0x64c2ad96013f70feull},
  {NULL, 20, 0x7a3888bc95545364ull},
  {NULL, 31, 0xc77e02ed4b201b9aull},
  {NULL, 32, 0x256d74350303a1baull},
  {NULL, 40, 0x59609c71697bb9dfull},
  {NULL, 47, 0x36eb9e6a4c2c5e4bull},
  {NULL, 48, 0x8dd56c332850baa6ull},
  {NULL, 56, 0xcbb722192b353999ull},
  {NULL, 64, 0x90b07e2158f88cc0ull},
  {NULL, 72, 0x24c9621701603741ull},
  {NULL, 80, 0x1d4c1d97ca684334ull},
  {NULL, 112, 0xd1a425d530652287ull},
  {NULL, 132, 0x72623be342c20ab5ull},
  {NULL, 256, 0x94c3dbdca59ddf57ull},
};

static const vector seed1[] = {
  {"This is a 32-byte testing string", 32, 0x6ce66a2e8d4979a5ull},
  {"The cat is out of the bag", 25, 0x5b1da0b43545d196ull},
  {"A 16-byte string", 16, 0x26af914213d0c915ull},
  {"The new string", 14, 0x62d9ca1b73250cb5ull},
  {"7 chars", 7, 0x90ab7c9f831cd940ull},
  {NULL, 3, 0x84ae4eb65b96617eull},
  {NULL, 6, 0xaceebc32a3c0d9e4ull},
  {NULL, 8, 0xdaa1a90ecb95f6f8ull},
  {NULL, 12, 0xec8eb3ef4af380b4ull},
  {NULL, 20, 0x07045bd31abba34cull},
  {NULL, 31, 0xd5f619fb2e62c4aeull},
  {NULL, 32, 0x5a336fd2c4c39abeull},
  {NULL, 40, 0x0e870b4623eea8ecull},
  {NULL, 47, 0xe552edd6bf419d1dull},
  {NULL, 48, 0x37d170ddcb1223e6ull},
  {NULL, 56, 0x1cd89e708e5098b6ull},
  {NULL, 64, 0x765490569ccd77f2ull},
  {NULL, 72, 0x19e9d77b86d01ee8ull},
  {NULL, 80, 0x25f83ee520c1d241ull},
  {NULL, 112, 0xd6007417091cd4c0ull},
  {NULL, 132, 0x3e49c2d3727b9cc9ull},
  {NULL, 256, 0xb2b3405ee5d65f4cull},
};

static const uint64_t rand0[] = {0x5555555555555555ull, 0x79e79e79e79e79e6ull, 0xaf5b2bd6caf5b2bcull, 0xeed5a85374f06b25ull, 0x1c42877a440ae8eeull, 0x0f45472b14548870ull};
static const uint64_t rand1[] = {0x31f9fec3a216a8e2ull, 0x3b9a95c9960f2e0bull, 0x598a4ee1bda1bb7bull, 0xa1d31cdf930f8008ull, 0x19a95c363ccfdb39ull, 0x1a24fa564cd4f59eull};

static unsigned char bulk[256];

static void check_vectors(const vector *vs, size_t count, uint64_t seed) {
  size_t i;
  for (i = 0; i < count; ++i) {
    const void *msg = vs[i].str ? (const void *)vs[i].str : (const void *)bulk;
    CHECK(komihash_impl::komihash(msg, vs[i].len, seed) == vs[i].hash);
  }
}

static void check_komirand(uint64_t seed, const uint64_t *expected, size_t n) {
  uint64_t s1 = seed, s2 = seed;
  size_t i;
  for (i = 0; i < n; ++i) CHECK(komihash_impl::komirand(&s1, &s2) == expected[i]);
}

/* The streamed hash equals the one-shot hash for every length, split at an
   uneven boundary. */
static void check_stream(void) {
  size_t n;
  for (n = 0; n <= sizeof bulk; ++n) {
    const size_t cut = n / 3 + 1 > n ? n : n / 3 + 1;
    komihash_impl::komihash_stream_t ctx;
    komihash_impl::komihash_stream_init(&ctx, 0x0123456789abcdefull);
    komihash_impl::komihash_stream_update(&ctx, bulk, cut);
    komihash_impl::komihash_stream_update(&ctx, bulk + cut, n - cut);
    CHECK(komihash_impl::komihash_stream_final(&ctx) ==
          komihash_impl::komihash(bulk, n, 0x0123456789abcdefull));
  }
}

/* Beyond KOMIHASH_BUFSIZE (768) the stream switches to hashing blocks. */
static void check_long_stream(void) {
  static unsigned char big[3000];
  static const size_t chunks[] = {1, 5, 63, 100, 767, 768, 1000};
  size_t i, off, len;
  for (i = 0; i < sizeof big; ++i) big[i] = (unsigned char)(i * 167 + 13);
  for (i = 0; i < sizeof chunks / sizeof chunks[0]; ++i) {
    komihash_impl::komihash_stream_t ctx;
    komihash_impl::komihash_stream_init(&ctx, 0);
    for (off = 0; off < sizeof big; off += len) {
      len = sizeof big - off < chunks[i] ? sizeof big - off : chunks[i];
      komihash_impl::komihash_stream_update(&ctx, big + off, len);
    }
    CHECK(komihash_impl::komihash_stream_final(&ctx) == komihash_impl::komihash(big, sizeof big, 0));
  }
}

/* rurban/smhasher's VerificationTest (KeysetTest.cpp): hash the keys {},
   {0}, ..., {0..254} with seed 256 minus the length, then the results as
   little-endian bytes with seed 0; the low 32 bits are the value main.cpp
   lists for komihash (0x8157FF6D, listed for 5.26). */
static void check_verification(void) {
  unsigned char hashes[256 * 8];
  int i, k;
  for (i = 0; i < 256; ++i) {
    const uint64_t h = komihash_impl::komihash(bulk, (size_t)i, (uint64_t)(256 - i));
    for (k = 0; k < 8; ++k) hashes[i * 8 + k] = (unsigned char)(h >> (8 * k));
  }
  CHECK((uint32_t)komihash_impl::komihash(hashes, sizeof hashes, 0) == 0x8157FF6Du);
}

int main(void) {
  size_t i;
  for (i = 0; i < sizeof bulk; ++i) bulk[i] = (unsigned char)i;
  check_vectors(seed0, sizeof seed0 / sizeof seed0[0], 0);
  check_vectors(seed1, sizeof seed1 / sizeof seed1[0], 0x0123456789abcdefull);
  check_komirand(0, rand0, sizeof rand0 / sizeof rand0[0]);
  check_komirand(0x0123456789abcdefull, rand1, sizeof rand1 / sizeof rand1[0]);
  check_stream();
  check_long_stream();
  check_verification();
  {
    const std::string s("The cat is out of the bag");
    uint64_t s1 = 0, s2 = 0;
    CHECK(::komihash(s.data(), s.size(), 0x0123456789abcdefull) == 0x5b1da0b43545d196ull);
    CHECK(::komirand(&s1, &s2) == 0x5555555555555555ull);
    CHECK(::komihash_stream_oneshot(s.data(), s.size(), 0) == 0xd15723521d3c37b1ull);
  }
  printf("komihash: %s\n", failures == 0 ? "ok" : "FAILED");
  return failures == 0 ? 0 : 1;
}
