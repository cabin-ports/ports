#include <oniguruma.h>

int main() {
  const OnigUChar pattern[] = "(?<unit>.)\\k<unit>";
  // A two-byte character followed by the same three-byte character twice.
  const OnigUChar text[] = "\xc3\xb1\xe7\x8c\xab\xe7\x8c\xab";
  const OnigUChar *end = text + sizeof(text) - 1;
  OnigEncoding enc = ONIG_ENCODING_UTF8;
  OnigRegex regex;
  if (onig_initialize(&enc, 1) != ONIG_NORMAL) return 1;
  if (onig_new(&regex, pattern, pattern + sizeof(pattern) - 1, ONIG_OPTION_NONE,
               enc, ONIG_SYNTAX_DEFAULT, 0) != ONIG_NORMAL) {
    onig_end();
    return 2;
  }

  OnigRegion match;
  onig_region_init(&match);
  const int pos = onig_search(regex, text, end, text, end, &match, ONIG_OPTION_NONE);
  const bool repeated = pos == 2 && match.num_regs == 2 && match.beg[0] == 2 &&
                        match.end[0] == 8 && match.beg[1] == 2 && match.end[1] == 5;
  const int prefix = onig_search(regex, text, text + 5, text, text + 5, &match,
                                 ONIG_OPTION_NONE);
  onig_region_free(&match, 0);
  onig_free(regex);
  onig_end();
  if (!repeated) return 3;
  return prefix == ONIG_MISMATCH ? 0 : 4;
}
