#include <flashlight/lib/sequence/criterion/cpu/FullConnectionCriterion.h>
#include <flashlight/lib/sequence/criterion/cpu/ViterbiPath.h>

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what, int line) {
  if (!ok) {
    std::fprintf(stderr, "flashlight-sequence: line %d: %s\n", line, what);
    ++failures;
  }
}

}  // namespace

#define CHECK(cond) check((cond), #cond, __LINE__)

using fl::lib::cpu::FullConnectionCriterion;
using fl::lib::cpu::ViterbiPath;
using fl::lib::seq::CriterionScaleMode;

// B=1, T=3, N=2: emissions favor labels 0,1,0; trans[cur * N + prev].
template <class Float>
void viterbi(const Float* trans, const int* expected) {
  const Float input[] = {1, 0, 0, 1, 1, 0};
  std::vector<char> ws(ViterbiPath<Float>::getWorkspaceSize(1, 3, 2));
  int path[3] = {-1, -1, -1};
  ViterbiPath<Float>::compute(1, 3, 2, input, trans, path, ws.data());
  for (int t = 0; t < 3; ++t) {
    CHECK(path[t] == expected[t]);
  }
}

// log-sum-exp over every path of score = sum input[t][p_t] + sum trans[p_t][p_{t-1}].
double bruteForce(const double* input, const double* trans) {
  double sum = 0;
  for (int p = 0; p < 8; ++p) {
    int s0 = p & 1, s1 = (p >> 1) & 1, s2 = (p >> 2) & 1;
    sum += std::exp(input[s0] + input[2 + s1] + input[4 + s2] +
                    trans[s1 * 2 + s0] + trans[s2 * 2 + s1]);
  }
  return std::log(sum);
}

template <class Float>
void fullConnection(double tol) {
  const double in[] = {0.5, -1.0, 2.0, 0.25, -0.75, 1.5};
  const double tr[] = {0.3, -0.6, 1.1, 0.2};
  const Float input[] = {Float(in[0]), Float(in[1]), Float(in[2]),
                         Float(in[3]), Float(in[4]), Float(in[5])};
  const Float trans[] = {Float(tr[0]), Float(tr[1]), Float(tr[2]), Float(tr[3])};
  const int targetSize[] = {1};
  std::vector<char> ws(FullConnectionCriterion<Float>::getWorkspaceSize(1, 3, 2));
  Float loss = 0;
  FullConnectionCriterion<Float>::forward(1, 3, 2, CriterionScaleMode::NONE, input,
                                          targetSize, trans, &loss, ws.data());
  const double expected = bruteForce(in, tr);
  CHECK(std::fabs(loss - expected) < tol);

  FullConnectionCriterion<Float>::forward(1, 3, 2, CriterionScaleMode::INPUT_SZ, input,
                                          targetSize, trans, &loss, ws.data());
  CHECK(std::fabs(loss - expected / 3) < tol);
}

int main() {
  const int zero[] = {0, 1, 0}, stay[] = {0, 0, 0};
  const float fzero[] = {0, 0, 0, 0}, fstay[] = {0, -5, -5, 0};
  const double dzero[] = {0, 0, 0, 0}, dstay[] = {0, -5, -5, 0};
  viterbi<float>(fzero, zero);
  viterbi<float>(fstay, stay);
  viterbi<double>(dzero, zero);
  viterbi<double>(dstay, stay);

  fullConnection<float>(1e-4);
  fullConnection<double>(1e-9);

  return failures == 0 ? 0 : 1;
}
