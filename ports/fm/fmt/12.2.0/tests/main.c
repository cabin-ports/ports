#include <fmt/fmt-c.h>

#include <string.h>

int main(void) {
  char buffer[16];
  int size = fmt_format(buffer, sizeof buffer, "{}:{:04x}", "port", 42);
  if (size != 9 || memcmp(buffer, "port:002a", 9) != 0) return 1;

  /* fmt_format returns the full length even when the buffer is short. */
  memset(buffer, '!', sizeof buffer);
  size = fmt_format(buffer, 3, "{}", 12345);
  if (size != 5 || memcmp(buffer, "123!", 4) != 0) return 2;
  return 0;
}
