/* Consumer: PMurHash, the portable MurmurHash3_x86_32 with progressive
   input, against SMHasher's verification value (src/main.cpp), which pins
   the output for every input length from 0 to 255 under its own seed. */
#include <PMurHash.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                  \
  do {                                                               \
    if (!(cond)) {                                                   \
      printf("main.c:%d: check failed: %s\n", __LINE__, #cond);      \
      ++failures;                                                    \
    }                                                                \
  } while (0)

/* src/KeysetTest.cpp VerificationTest: hash the keys {}, {0}, ..., {0..254}
   with seed 256 minus the length, store each result as little-endian bytes,
   then hash the results with seed 0; that hash is the verification value. */
static unsigned long verification(void) {
  unsigned char key[256], hashes[256 * 4];
  int i, k;
  memset(key, 0, sizeof key);
  for (i = 0; i < 256; ++i) {
    const unsigned long h = PMurHash32((MH_UINT32)(256 - i), key, i);
    key[i] = (unsigned char)i;
    for (k = 0; k < 4; ++k) hashes[i * 4 + k] = (unsigned char)(h >> (8 * k));
  }
  return PMurHash32(0, hashes, (int)sizeof hashes);
}

/* The same hash fed in pieces of `step` bytes through the progressive API. */
static unsigned long progressive(const unsigned char *p, int n, MH_UINT32 seed,
                                 int step) {
  MH_UINT32 h = seed, carry = 0;
  int done = 0;
  while (done < n) {
    const int part = n - done < step ? n - done : step;
    PMurHash32_Process(&h, &carry, p + done, part);
    done += part;
  }
  return PMurHash32_Result(h, carry, (MH_UINT32)n);
}

int main(void) {
  unsigned char buf[300];
  int i, step, n, ok = 1;

  CHECK(verification() == 0xB0F57EE3UL);

  CHECK(PMurHash32(0, "", 0) == 0UL);
  CHECK(PMurHash32(1, "", 0) == 0x514E28B7UL);
  CHECK(PMurHash32(0, "hello", 5) == 0x248BFA47UL);

  for (i = 0; i < 300; ++i) buf[i] = (unsigned char)(i * 7 + 3);
  for (step = 1; step <= 9; ++step)
    for (n = 0; n < 200; ++n)
      ok = ok && progressive(buf, n, (MH_UINT32)(0x1234 + n), step) ==
                     PMurHash32((MH_UINT32)(0x1234 + n), buf, n);
  CHECK(ok);

  if (failures) return 1;
  puts("murmurhash: ok");
  return 0;
}
