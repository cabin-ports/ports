#include <oniguruma.h>

int main(void) {
  static const OnigUChar pattern[] = "(\\p{Greek}+)!";
  static const OnigUChar text[] = "x\xce\xb1\xce\xb2!y"; /* x, alpha, beta, !, y */
  static const OnigUChar other[] = "ab!";
  const OnigUChar *end = text + sizeof(text) - 1;
  const OnigUChar *other_end = other + sizeof(other) - 1;
  OnigEncoding enc = ONIG_ENCODING_UTF8;
  OnigRegex regex;
  OnigRegion match;
  int pos, matched, mismatch;

  if (onig_initialize(&enc, 1) != ONIG_NORMAL) return 1;
  if (onig_new(&regex, pattern, pattern + sizeof(pattern) - 1, ONIG_OPTION_NONE,
               enc, ONIG_SYNTAX_DEFAULT, 0) != ONIG_NORMAL) {
    onig_end();
    return 2;
  }

  onig_region_init(&match);
  pos = onig_search(regex, text, end, text, end, &match, ONIG_OPTION_NONE);
  matched = pos == 1 && match.num_regs == 2 && match.beg[0] == 1 &&
            match.end[0] == 6 && match.beg[1] == 1 && match.end[1] == 5;
  mismatch = onig_search(regex, other, other_end, other, other_end, &match,
                         ONIG_OPTION_NONE);

  onig_region_free(&match, 0);
  onig_free(regex);
  onig_end();
  if (!matched) return 3;
  return mismatch == ONIG_MISMATCH ? 0 : 4;
}
