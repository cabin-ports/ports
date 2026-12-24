#include <stdio.h>
#include <string.h>

#include <libpsl.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static int same(const char *a, const char *b) {
  return a != NULL && strcmp(a, b) == 0;
}

int main(void) {
  const psl_ctx_t *psl = psl_builtin();
  const int listed = PSL_TYPE_ANY | PSL_TYPE_NO_STAR_RULE;
  char *lower = NULL;

  CHECK(strncmp(psl_get_version(), PSL_VERSION, strlen(PSL_VERSION)) == 0);
  CHECK(psl != NULL && psl_suffix_count(psl) > 10000);

  CHECK(psl_is_public_suffix(psl, "co.uk"));
  CHECK(!psl_is_public_suffix(psl, "example.co.uk"));
  CHECK(same(psl_unregistrable_domain(psl, "www.example.co.uk"), "co.uk"));
  CHECK(
      same(psl_registrable_domain(psl, "www.example.co.uk"), "example.co.uk"));
  CHECK(psl_registrable_domain(psl, "co.uk") == NULL);

  /* The list has the rules "*.ck" and "!www.ck". */
  CHECK(psl_is_public_suffix(psl, "any.ck"));
  CHECK(!psl_is_public_suffix(psl, "www.ck"));

  /* github.io is in the private section only. */
  CHECK(psl_is_public_suffix2(psl, "github.io", PSL_TYPE_PRIVATE));
  CHECK(!psl_is_public_suffix2(psl, "github.io", PSL_TYPE_ICANN));

  /* One rule in both spellings: U+9999 U+6E2F, Hong Kong.  Without the flag,
     any single label is a suffix. */
  CHECK(psl_is_public_suffix2(psl, "\xe9\xa6\x99\xe6\xb8\xaf", listed));
  CHECK(psl_is_public_suffix2(psl, "xn--j6w193g", listed));
  CHECK(!psl_is_public_suffix2(psl, "xn--j6w193h", listed));

  CHECK(psl_is_cookie_domain_acceptable(psl, "www.example.co.uk",
                                        "example.co.uk"));
  CHECK(!psl_is_cookie_domain_acceptable(psl, "www.example.co.uk", "co.uk"));
  CHECK(!psl_is_cookie_domain_acceptable(psl, "www.example.co.uk",
                                         "other.co.uk"));

  CHECK(psl_str_to_utf8lower("WWW.Example.ORG", "utf-8", NULL, &lower) ==
        PSL_SUCCESS);
  CHECK(same(lower, "www.example.org"));
  psl_free_string(lower);
  lower = NULL;

  /* U+00C4 becomes U+00E4 where the port uses an IDNA library. */
#if defined(__APPLE__) || defined(_MSC_VER)
  CHECK(psl_str_to_utf8lower("\xc3\x84.ORG", "utf-8", "en", &lower) ==
        PSL_SUCCESS);
  CHECK(same(lower, "\xc3\xa4.org"));
  psl_free_string(lower);
#else
  CHECK(psl_str_to_utf8lower("\xc3\x84.ORG", "utf-8", "en", &lower) !=
        PSL_SUCCESS);
#endif
  return 0;
}
