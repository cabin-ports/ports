// Consumer: every MurmurHash2 and MurmurHash3 function against SMHasher's
// verification values (src/main.cpp), which pin the output for every input
// length from 0 to 255 under its own seed; MurmurHash1, for which upstream
// lists no value, against an independent model of its algorithm.
#include <MurmurHash1.h>
#include <MurmurHash2.h>
#include <MurmurHash3.h>

#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::printf("main.cc:%d: check failed: %s\n", __LINE__, #cond);   \
      ++failures;                                                       \
    }                                                                   \
  } while (0)

typedef void (*hash_fn)(const void *, int, uint32_t, void *);

#define WRAP32(name, call)                                  \
  static void name(const void *k, int n, uint32_t s, void *o) { \
    const uint32_t h = call(k, n, s);                       \
    std::memcpy(o, &h, 4);                                  \
  }
WRAP32(h2, MurmurHash2)
WRAP32(h2a, MurmurHash2A)
WRAP32(h2n, MurmurHashNeutral2)
WRAP32(h2al, MurmurHashAligned2)

static void h64a(const void *k, int n, uint32_t s, void *o) {
  const uint64_t h = MurmurHash64A(k, n, s);
  std::memcpy(o, &h, 8);
}
static void h64b(const void *k, int n, uint32_t s, void *o) {
  const uint64_t h = MurmurHash64B(k, n, s);
  std::memcpy(o, &h, 8);
}

// MurmurHash1 as its author specifies it: m = 0xc6a4a793, r = 16.
static uint32_t model1(const unsigned char *p, int n, uint32_t seed) {
  const uint32_t m = 0xc6a4a793u;
  uint32_t h = seed ^ (uint32_t)n * m;
  for (; n >= 4; p += 4, n -= 4) {
    h += (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
         (uint32_t)p[3] << 24;
    h *= m;
    h ^= h >> 16;
  }
  switch (n) {
    case 3: h += (uint32_t)p[2] << 16;  // fall through
    case 2: h += (uint32_t)p[1] << 8;   // fall through
    case 1: h += p[0]; h *= m; h ^= h >> 16;
  }
  h *= m;
  h ^= h >> 10;
  h *= m;
  h ^= h >> 17;
  return h;
}

// src/KeysetTest.cpp VerificationTest: hash the keys {}, {0}, ..., {0..254}
// with seed 256 minus the length, then hash the results with seed 0; the
// first four bytes of that hash, little-endian, are the verification value.
static uint32_t verification(hash_fn hash, int bytes) {
  unsigned char key[256], hashes[256 * 16], last[16];
  std::memset(key, 0, sizeof key);
  std::memset(hashes, 0, sizeof hashes);
  std::memset(last, 0, sizeof last);
  for (int i = 0; i < 256; ++i) {
    hash(key, i, (uint32_t)(256 - i), hashes + i * bytes);
    key[i] = (unsigned char)i;
  }
  hash(hashes, bytes * 256, 0, last);
  return (uint32_t)last[0] | (uint32_t)last[1] << 8 | (uint32_t)last[2] << 16 |
         (uint32_t)last[3] << 24;
}

int main() {
  CHECK(verification(h2, 4) == 0x27864C1Eu);
  CHECK(verification(h2a, 4) == 0x7FBD4396u);
  CHECK(verification(h64a, 8) == 0x1F0D3804u);
  CHECK(verification(h64b, 8) == 0xDD537C05u);
  // The endian-neutral and aligned variants return MurmurHash2's values.
  CHECK(verification(h2n, 4) == 0x27864C1Eu);
  CHECK(verification(h2al, 4) == 0x27864C1Eu);

  CHECK(verification(MurmurHash3_x86_32, 4) == 0xB0F57EE3u);
  CHECK(verification(MurmurHash3_x86_128, 16) == 0xB3ECE62Au);
  CHECK(verification(MurmurHash3_x64_128, 16) == 0x6384BA69u);

  // At every length and at every alignment: MurmurHash1 against the model,
  // and the aligned and endian-neutral variants against their plain forms.
  unsigned char buf[300];
  for (int i = 0; i < 300; ++i) buf[i] = (unsigned char)(i * 7 + 3);
  bool model_ok = true, aligned_ok = true, aligned2_ok = true, neutral_ok = true;
  for (int off = 0; off < 4; ++off)
    for (int n = 0; n < 200; ++n) {
      const uint32_t seed = 0x1234u + (uint32_t)n;
      const uint32_t want = model1(buf + off, n, seed);
      model_ok = model_ok && MurmurHash1(buf + off, n, seed) == want;
      aligned_ok = aligned_ok && MurmurHash1Aligned(buf + off, n, seed) == want;
      const uint32_t want2 = MurmurHash2(buf + off, n, seed);
      aligned2_ok =
          aligned2_ok && MurmurHashAligned2(buf + off, n, seed) == want2;
      neutral_ok = neutral_ok && MurmurHashNeutral2(buf + off, n, seed) == want2;
    }
  CHECK(model_ok);
  CHECK(aligned_ok);
  CHECK(aligned2_ok);
  CHECK(neutral_ok);

  // Well-known MurmurHash3_x86_32 values.
  uint32_t out = 1;
  MurmurHash3_x86_32("", 0, 0, &out);
  CHECK(out == 0u);
  MurmurHash3_x86_32("", 0, 1, &out);
  CHECK(out == 0x514E28B7u);
  MurmurHash3_x86_32("hello", 5, 0, &out);
  CHECK(out == 0x248BFA47u);

  if (failures) return 1;
  std::puts("murmurhash: ok");
  return 0;
}
