#include <esa.hxx>

#include <cstdio>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                           \
  do {                                                        \
    if (!(cond)) {                                            \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond);     \
      ++failures;                                             \
    }                                                         \
  } while (0)

int main() {
  const char* text = "abracadabra";
  const int n = 11;
  std::vector<int> T(text, text + n);

  static const int expectedSA[n] = {10, 7, 0, 3, 5, 8, 1, 4, 6, 9, 2};
  // Internal nodes as (L, R, D): the suffixes SA[L..R-1] share D symbols.
  static const int expectedNodes[5][3] = {
      {1, 3, 4}, {0, 5, 1}, {5, 7, 3}, {9, 11, 2}, {0, 11, 0}};

  std::vector<int> SA(n), L(n), R(n), D(n);
  int nodeNum = 0;
  CHECK(esaxx(T.begin(), SA.begin(), L.begin(), R.begin(), D.begin(), n, 256,
              nodeNum) == 0);
  CHECK(nodeNum == 5);
  for (int i = 0; i < n; ++i) CHECK(SA[i] == expectedSA[i]);
  for (int i = 0; i < 5; ++i) {
    CHECK(L[i] == expectedNodes[i][0]);
    CHECK(R[i] == expectedNodes[i][1]);
    CHECK(D[i] == expectedNodes[i][2]);
  }

  // sais.hxx is the suffix array builder esaxx() uses.
  std::vector<int> SA2(n);
  CHECK(saisxx(T.begin(), SA2.begin(), n, 256) == 0);
  CHECK(SA2 == SA);

  // A non-positive alphabet size is rejected.
  nodeNum = -1;
  CHECK(esaxx(T.begin(), SA.begin(), L.begin(), R.begin(), D.begin(), n, 0,
              nodeNum) == -1);
  CHECK(nodeNum == -1);

  if (failures == 0) std::printf("esaxx OK\n");
  return failures == 0 ? 0 : 1;
}
