#include <libhat/c/libhat.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      fprintf(stderr, "libhat: %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

int main(void) {
  unsigned char buf[256];
  const unsigned char code[] = {0x48, 0x8D, 0x05, 0x11, 0x22, 0x33, 0x44, 0xE8};
  const libhat_signature* sig = NULL;
  const libhat_signature* bad = NULL;
  const void* res = NULL;

  memset(buf, 0, sizeof buf);
  memcpy(buf + 200, code, sizeof code);

  CHECK(strcmp(libhat_get_version(), "0.11.1") == 0);
  CHECK(libhat_get_version_num() == 0x000B01);

  CHECK(libhat_parse_signature("48 8D 05 ? ? ? ? E8", &sig) == libhat_success);
  CHECK(libhat_find_pattern(sig, buf, sizeof buf, &res, libhat_alignment_x1,
                            libhat_hint_none) == libhat_success);
  CHECK(res == buf + 200);
  libhat_free(sig);

  CHECK(libhat_parse_signature("48 8D 05 ? ? ? ? E9", &sig) == libhat_success);
  CHECK(libhat_find_pattern(sig, buf, sizeof buf, &res, libhat_alignment_x1,
                            libhat_hint_none) == libhat_success);
  CHECK(res == NULL);
  libhat_free(sig);

  /* Bytes and mask: a zero mask byte is a wildcard. */
  {
    const char bytes[] = {0x22, 0x00, 0x44};
    const char mask[] = {(char)0xFF, 0x00, (char)0xFF};
    CHECK(libhat_create_signature(bytes, mask, 3, &sig) == libhat_success);
    CHECK(libhat_find_pattern(sig, buf, sizeof buf, &res, libhat_alignment_x1,
                              libhat_hint_none) == libhat_success);
    CHECK(res == buf + 204);
    libhat_free(sig);
  }

  CHECK(libhat_parse_signature("", &bad) == libhat_err_sig_empty_signature);
  CHECK(bad == NULL);
  CHECK(strcmp(libhat_status_to_string(libhat_err_sig_empty_signature),
               "libhat_err_sig_empty_signature") == 0);

  return failures == 0 ? 0 : 1;
}
