#define NANOPRINTF_IMPLEMENTATION
#include <nanoprintf.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                  \
    }                                                            \
  } while (0)

static int calls;
static void count_putc(int c, void *ctx) {
  (void)c;
  *(int *)ctx += 1;
  ++calls;
}

int main(void) {
  char b[64];
  char s[4];
  int n = 0;

  n = npf_snprintf(b, sizeof b, "%d|%5s|%-3x|%#x", -42, "ab", 255, 255);
  CHECK(n == 18);
  CHECK(strcmp(b, "-42|   ab|ff |0xff") == 0);

  n = npf_snprintf(b, sizeof b, "%.2f", 0.25);
  CHECK(n == 4);
  CHECK(strcmp(b, "0.25") == 0);

  /* Truncation returns the full length and keeps the terminator. */
  n = npf_snprintf(s, sizeof s, "%s", "hello");
  CHECK(n == 5);
  CHECK(strcmp(s, "hel") == 0);

  n = 0;
  CHECK(npf_pprintf(count_putc, &n, "%u", 12345u) == 5);
  CHECK(n == 5 && calls == 5);

  return 0;
}
