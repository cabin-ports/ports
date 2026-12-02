/* Consumer test from C: global, prefix and infix alignment with checked
   distances and locations, a k bound, the alignment path and both CIGAR
   formats, and additional equalities. */
#include <edlib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                 \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

int main(void) {
  EdlibAlignResult r;
  EdlibAlignConfig config;
  char* cigar;

  /* The README's example. */
  r = edlibAlign("hello", 5, "world!", 6, edlibDefaultAlignConfig());
  CHECK(r.status == EDLIB_STATUS_OK);
  CHECK(r.editDistance == 5);
  CHECK(r.numLocations == 1 && r.endLocations[0] == 5);
  CHECK(r.alignment == NULL);
  edlibFreeAlignResult(r);

  /* Global: one query character missing from the target. */
  config = edlibNewAlignConfig(-1, EDLIB_MODE_NW, EDLIB_TASK_PATH, NULL, 0);
  r = edlibAlign("ACGT", 4, "AGT", 3, config);
  CHECK(r.status == EDLIB_STATUS_OK && r.editDistance == 1);
  CHECK(r.numLocations == 1 && r.startLocations[0] == 0 &&
        r.endLocations[0] == 2);
  CHECK(r.alignmentLength == 4);
  CHECK(r.alignment[0] == EDLIB_EDOP_MATCH);
  CHECK(r.alignment[1] == EDLIB_EDOP_INSERT);
  CHECK(r.alignment[2] == EDLIB_EDOP_MATCH);
  CHECK(r.alignment[3] == EDLIB_EDOP_MATCH);
  cigar = edlibAlignmentToCigar(r.alignment, r.alignmentLength,
                                EDLIB_CIGAR_STANDARD);
  CHECK(strcmp(cigar, "1M1I2M") == 0);
  free(cigar);
  cigar = edlibAlignmentToCigar(r.alignment, r.alignmentLength,
                                EDLIB_CIGAR_EXTENDED);
  CHECK(strcmp(cigar, "1=1I2=") == 0);
  free(cigar);
  edlibFreeAlignResult(r);

  /* A target character missing from the query, and a mismatch. */
  r = edlibAlign("ABD", 3, "AXBD", 4, config);
  CHECK(r.editDistance == 1 && r.alignmentLength == 4);
  CHECK(r.alignment[1] == EDLIB_EDOP_DELETE);
  edlibFreeAlignResult(r);
  r = edlibAlign("ABC", 3, "ABX", 3, config);
  CHECK(r.editDistance == 1 && r.alignment[2] == EDLIB_EDOP_MISMATCH);
  cigar = edlibAlignmentToCigar(r.alignment, r.alignmentLength,
                                EDLIB_CIGAR_EXTENDED);
  CHECK(strcmp(cigar, "2=1X") == 0);
  free(cigar);
  edlibFreeAlignResult(r);

  /* Infix: the query occurs inside the target for free. */
  config = edlibNewAlignConfig(-1, EDLIB_MODE_HW, EDLIB_TASK_LOC, NULL, 0);
  r = edlibAlign("ACT", 3, "CGACTGAC", 8, config);
  CHECK(r.editDistance == 0);
  CHECK(r.numLocations == 1 && r.startLocations[0] == 2 &&
        r.endLocations[0] == 4);
  edlibFreeAlignResult(r);

  /* Prefix: the target's tail is free. */
  config = edlibNewAlignConfig(-1, EDLIB_MODE_SHW, EDLIB_TASK_DISTANCE, NULL, 0);
  r = edlibAlign("AACT", 4, "AACTGGC", 7, config);
  CHECK(r.editDistance == 0);
  CHECK(r.numLocations == 1 && r.endLocations[0] == 3);
  edlibFreeAlignResult(r);

  /* A bound below the distance reports -1 and no locations. */
  config = edlibNewAlignConfig(2, EDLIB_MODE_NW, EDLIB_TASK_DISTANCE, NULL, 0);
  r = edlibAlign("hello", 5, "world!", 6, config);
  CHECK(r.status == EDLIB_STATUS_OK && r.editDistance == -1);
  CHECK(r.endLocations == NULL && r.numLocations == 0);
  edlibFreeAlignResult(r);
  config = edlibNewAlignConfig(5, EDLIB_MODE_NW, EDLIB_TASK_DISTANCE, NULL, 0);
  r = edlibAlign("hello", 5, "world!", 6, config);
  CHECK(r.editDistance == 5);
  edlibFreeAlignResult(r);

  /* Additional equalities make the comparison case-insensitive. */
  {
    EdlibEqualityPair pairs[4];
    const char* lower = "helo";
    const char* upper = "HELO";
    int i;
    for (i = 0; i < 4; ++i) {
      pairs[i].first = lower[i];
      pairs[i].second = upper[i];
    }
    r = edlibAlign("hello", 5, "HELLO", 5, edlibDefaultAlignConfig());
    CHECK(r.editDistance == 5);
    edlibFreeAlignResult(r);
    config = edlibNewAlignConfig(-1, EDLIB_MODE_NW, EDLIB_TASK_DISTANCE, pairs, 4);
    r = edlibAlign("hello", 5, "HELLO", 5, config);
    CHECK(r.editDistance == 0);
    edlibFreeAlignResult(r);
  }

  if (failures != 0) return 1;
  puts("edlib C consumer: ok");
  return 0;
}
