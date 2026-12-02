// Consumer test from C++: the header's extern "C" API with std::string
// sequences: global, prefix and infix alignment, a k bound, the alignment
// path and both CIGAR formats, and additional equalities.
#include <edlib.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);            \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

static EdlibAlignResult align(const std::string& q, const std::string& t,
                              const EdlibAlignConfig& c) {
  return edlibAlign(q.data(), static_cast<int>(q.size()), t.data(),
                    static_cast<int>(t.size()), c);
}

static std::string cigar(const EdlibAlignResult& r, EdlibCigarFormat f) {
  char* c = edlibAlignmentToCigar(r.alignment, r.alignmentLength, f);
  std::string s(c);
  std::free(c);
  return s;
}

int main() {
  EdlibAlignResult r = align("hello", "world!", edlibDefaultAlignConfig());
  CHECK(r.status == EDLIB_STATUS_OK);
  CHECK(r.editDistance == 5);
  CHECK(r.numLocations == 1 && r.endLocations[0] == 5);
  edlibFreeAlignResult(r);

  EdlibAlignConfig path =
      edlibNewAlignConfig(-1, EDLIB_MODE_NW, EDLIB_TASK_PATH, NULL, 0);
  r = align("kitten", "sitting", path);
  CHECK(r.editDistance == 3);
  CHECK(r.alignmentLength == 7);
  edlibFreeAlignResult(r);

  r = align("ACGT", "AGT", path);
  CHECK(r.editDistance == 1 && r.alignmentLength == 4);
  CHECK(cigar(r, EDLIB_CIGAR_STANDARD) == "1M1I2M");
  CHECK(cigar(r, EDLIB_CIGAR_EXTENDED) == "1=1I2=");
  edlibFreeAlignResult(r);

  r = align("ABD", "AXBD", path);
  CHECK(r.editDistance == 1 && r.alignment[1] == EDLIB_EDOP_DELETE);
  edlibFreeAlignResult(r);
  r = align("ABC", "ABX", path);
  CHECK(r.editDistance == 1 && cigar(r, EDLIB_CIGAR_EXTENDED) == "2=1X");
  edlibFreeAlignResult(r);

  r = align("ACT", "CGACTGAC",
            edlibNewAlignConfig(-1, EDLIB_MODE_HW, EDLIB_TASK_LOC, NULL, 0));
  CHECK(r.editDistance == 0);
  CHECK(r.numLocations == 1 && r.startLocations[0] == 2 &&
        r.endLocations[0] == 4);
  edlibFreeAlignResult(r);

  r = align("AACT", "AACTGGC",
            edlibNewAlignConfig(-1, EDLIB_MODE_SHW, EDLIB_TASK_DISTANCE, NULL,
                                0));
  CHECK(r.editDistance == 0);
  CHECK(r.numLocations == 1 && r.endLocations[0] == 3);
  edlibFreeAlignResult(r);

  r = align("hello", "world!",
            edlibNewAlignConfig(2, EDLIB_MODE_NW, EDLIB_TASK_DISTANCE, NULL,
                                0));
  CHECK(r.editDistance == -1);
  CHECK(r.endLocations == NULL && r.numLocations == 0);
  edlibFreeAlignResult(r);

  std::vector<EdlibEqualityPair> pairs;
  const std::string lower = "helo", upper = "HELO";
  for (std::size_t i = 0; i < lower.size(); ++i) {
    EdlibEqualityPair p = {lower[i], upper[i]};
    pairs.push_back(p);
  }
  r = align("hello", "HELLO", edlibDefaultAlignConfig());
  CHECK(r.editDistance == 5);
  edlibFreeAlignResult(r);
  r = align("hello", "HELLO",
            edlibNewAlignConfig(-1, EDLIB_MODE_NW, EDLIB_TASK_DISTANCE,
                                pairs.data(), static_cast<int>(pairs.size())));
  CHECK(r.editDistance == 0);
  edlibFreeAlignResult(r);

  if (failures != 0) return 1;
  std::puts("edlib C++ consumer: ok");
  return 0;
}
