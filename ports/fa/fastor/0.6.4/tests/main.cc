#include <Fastor/Fastor.h>

#include <cmath>
#include <cstdio>

using namespace Fastor;

static int failures = 0;

static void expect_near(const char* what, double got, double want) {
  if (!(std::abs(got - want) <= 1e-12)) {
    std::printf("FAIL %s: got %.17g, want %.17g\n", what, got, want);
    ++failures;
  }
}

static void expect_tensor(const char* what, const Tensor<double, 2, 2>& got,
                          const double (&want)[2][2]) {
  for (int i = 0; i < 2; ++i)
    for (int j = 0; j < 2; ++j)
      expect_near(what, got(i, j), want[i][j]);
}

int main() {
  Tensor<double, 2, 2> A = {{1, 2}, {3, 4}};

  expect_near("determinant", determinant(A), -2.0);
  expect_near("trace", trace(A), 5.0);

  Tensor<double, 2, 2> AA = matmul(A, A);
  expect_tensor("matmul", AA, {{7, 10}, {15, 22}});

  Tensor<double, 2, 2> Ainv = inverse(A);
  expect_tensor("inverse", Ainv, {{-2, 1}, {1.5, -0.5}});

  // C_ik = A_ij A_jk, the same contraction as matmul.
  Tensor<double, 2, 2> E = einsum<Index<0, 1>, Index<1, 2>>(A, A);
  expect_tensor("einsum", E, {{7, 10}, {15, 22}});

  if (failures != 0) return 1;
  std::puts("fastor ok");
  return 0;
}
