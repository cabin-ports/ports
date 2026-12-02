#include <fmem.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                               \
  do {                                                                         \
    if (!(c)) {                                                                \
      printf("FAILED: %s (line %d)\n", #c, __LINE__);                          \
      return 1;                                                                \
    }                                                                          \
  } while (0)

/* Upstream's test/tests.c append and cursor cases, in binary mode. */
int main(void) {
  fmem fm;
  FILE *f;
  void *base = NULL;
  size_t size = 0;

  fmem_init(&fm);
  f = fmem_open(&fm, "w+b");
  CHECK(f != NULL);
  CHECK(fprintf(f, "abcd") == 4);
  CHECK(fflush(f) == 0);
  fmem_mem(&fm, &base, &size);
  CHECK(size == 4 && memcmp(base, "abcd", 4) == 0);
  CHECK(fprintf(f, "efgh") == 4);
  CHECK(fflush(f) == 0);
  fmem_mem(&fm, &base, &size);
  CHECK(size == 8 && memcmp(base, "abcdefgh", 8) == 0);
  CHECK(fclose(f) == 0);
  fmem_term(&fm);

  fmem_init(&fm);
  f = fmem_open(&fm, "w+b");
  CHECK(f != NULL);
  CHECK(fprintf(f, "abcd") == 4);
  CHECK(fseek(f, 2, SEEK_SET) == 0);
  CHECK(fprintf(f, "efgh") == 4);
  CHECK(fflush(f) == 0);
  fmem_mem(&fm, &base, &size);
  CHECK(size == 6 && memcmp(base, "abefgh", 6) == 0);
  CHECK(fclose(f) == 0);
  fmem_term(&fm);
  return 0;
}
