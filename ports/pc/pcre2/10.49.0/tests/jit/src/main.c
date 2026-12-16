/* The jit feature: each code-unit width library compiles a pattern to
   machine code, and pcre2_jit_match finds what the interpreter finds. */
#define PCRE2_CODE_UNIT_WIDTH 0
#include <pcre2.h>

#include <stdio.h>
#include <string.h>

static int fail(int width, const char *what) {
  fprintf(stderr, "pcre2 jit, %d-bit: %s\n", width, what);
  return 1;
}

/* The first match backtracks out of "a=;"; the second starts where it
   ends, and nothing matches after that. */
static const char pattern[] = "(\\w+)=(\\d+|none);";
static const char subject[] = "a=; key=none; n=42;";
#define LENGTH (sizeof subject - 1)
static const PCRE2_SIZE expected[2][6] = {{4, 13, 4, 7, 8, 12},
                                          {14, 19, 14, 15, 16, 18}};

#define CHECK_WIDTH(W)                                                       \
  static int check_##W(void) {                                               \
    PCRE2_UCHAR##W pat[sizeof pattern];                                      \
    PCRE2_UCHAR##W subj[LENGTH];                                             \
    PCRE2_SIZE start = 0;                                                    \
    PCRE2_SIZE erroff;                                                       \
    size_t jit_size = 0;                                                     \
    uint32_t jit = 0;                                                        \
    int err, i, rc = 0;                                                      \
    pcre2_code_##W *re;                                                      \
    pcre2_match_data_##W *jit_md, *md;                                       \
    pcre2_match_context_##W *mctx;                                           \
    pcre2_jit_stack_##W *stack;                                              \
    for (i = 0; i < (int)sizeof pattern; i++)                                \
      pat[i] = (PCRE2_UCHAR##W)pattern[i];                                   \
    for (i = 0; i < (int)LENGTH; i++) subj[i] = (PCRE2_UCHAR##W)subject[i];  \
    if (pcre2_config_##W(PCRE2_CONFIG_JIT, &jit) != 0 || jit != 1)           \
      return fail(W, "PCRE2_CONFIG_JIT is not 1");                           \
    re = pcre2_compile_##W(pat, PCRE2_ZERO_TERMINATED, 0, &err, &erroff,     \
                           NULL);                                            \
    if (re == NULL) return fail(W, "compile");                               \
    if (pcre2_jit_compile_##W(re, PCRE2_JIT_COMPLETE) != 0)                  \
      return fail(W, "pcre2_jit_compile");                                   \
    if (pcre2_pattern_info_##W(re, PCRE2_INFO_JITSIZE, &jit_size) != 0 ||    \
        jit_size == 0)                                                       \
      return fail(W, "no machine code");                                     \
    jit_md = pcre2_match_data_create_from_pattern_##W(re, NULL);             \
    md = pcre2_match_data_create_from_pattern_##W(re, NULL);                 \
    mctx = pcre2_match_context_create_##W(NULL);                             \
    stack = pcre2_jit_stack_create_##W(32 * 1024, 512 * 1024, NULL);        \
    if (jit_md == NULL || md == NULL || mctx == NULL || stack == NULL)       \
      return fail(W, "match data, context or JIT stack");                    \
    pcre2_jit_stack_assign_##W(mctx, NULL, stack);                           \
    for (i = 0; i < 2 && rc == 0; i++) {                                     \
      if (pcre2_jit_match_##W(re, subj, LENGTH, start, 0, jit_md, mctx) !=   \
              3 ||                                                           \
          memcmp(pcre2_get_ovector_pointer_##W(jit_md), expected[i],         \
                 sizeof expected[i]) != 0)                                   \
        rc = fail(W, "pcre2_jit_match offsets");                             \
      else if (pcre2_match_##W(re, subj, LENGTH, start, PCRE2_NO_JIT, md,    \
                               NULL) != 3 ||                                 \
               memcmp(pcre2_get_ovector_pointer_##W(md), expected[i],        \
                      sizeof expected[i]) != 0)                              \
        rc = fail(W, "interpreter offsets");                                 \
      start = expected[i][1];                                                \
    }                                                                        \
    if (rc == 0 && pcre2_jit_match_##W(re, subj, LENGTH, start, 0, jit_md,   \
                                       mctx) != PCRE2_ERROR_NOMATCH)         \
      rc = fail(W, "pcre2_jit_match past the last match");                   \
    pcre2_jit_stack_free_##W(stack);                                         \
    pcre2_match_context_free_##W(mctx);                                      \
    pcre2_match_data_free_##W(md);                                           \
    pcre2_match_data_free_##W(jit_md);                                       \
    pcre2_code_free_##W(re);                                                 \
    return rc;                                                               \
  }

CHECK_WIDTH(8)
CHECK_WIDTH(16)
CHECK_WIDTH(32)

int main(void) {
  if (check_8() || check_16() || check_32()) return 1;
  puts("pcre2 jit ok");
  return 0;
}
