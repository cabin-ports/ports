/* The C parser on its own: no C++ library is built for this package. */
#include <ini.h>

#include <stdio.h>
#include <string.h>

static int handler(void *user, const char *section, const char *name, const char *value)
{
  char *seen = user;
  /* A value the handler refuses is an error at its line. */
  if (strcmp(value, "refused") == 0)
    return 0;
  sprintf(seen + strlen(seen), "%s.%s=%s;", section, name, value);
  return 1;
}

int main(void)
{
  char seen[200] = "";
  if (ini_parse_string("top = 1\n[a]\nx = one ; comment\n[b]\ny: two\n", handler, seen) != 0 ||
      strcmp(seen, ".top=1;a.x=one;b.y=two;") != 0) {
    fprintf(stderr, "FAIL: parsed %s\n", seen);
    return 1;
  }
  if (ini_parse_string("[a]\nx = 1\ny = refused\n", handler, seen) != 3) {
    fprintf(stderr, "FAIL: the refused value is on line 3\n");
    return 1;
  }
  return 0;
}
