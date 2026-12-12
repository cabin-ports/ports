// Consumer test for cabin-ports/ltla-powerit: the dominant eigenpair of
// small matrices through compute() (row- and column-major, one and several
// threads), compute_core() with a custom multiply, and fill_starting_vector().
#include <powerit/powerit.hpp>

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <random>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

bool close(double a, double b, double eps = 1e-4) { return std::fabs(a - b) < eps; }

// Power iteration finds the eigenvector up to sign.
void orient(std::vector<double>& v) {
  for (double x : v) {
    if (std::fabs(x) > 1e-6) {
      if (x < 0) for (double& y : v) y = -y;
      return;
    }
  }
}

}  // namespace

int main() {
  const double root2 = std::sqrt(2.0);

  // Symmetric, eigenvalues 2 + sqrt(2), 2, 2 - sqrt(2); the dominant
  // eigenvector is (1, sqrt(2), 1) / 2.
  const std::vector<double> sym = {2, 1, 0, 1, 2, 1, 0, 1, 2};
  for (bool row_major : {true, false}) {
    for (int threads : {1, 2}) {
      std::mt19937_64 rng(42);
      std::vector<double> vec(3);
      powerit::Options opt;
      opt.num_threads = threads;
      auto res = powerit::compute(3, sym.data(), row_major, vec.data(), rng, opt);
      orient(vec);
      check(res.iterations > 0, "symmetric: converged");
      check(close(res.value, 2 + root2), "symmetric: eigenvalue");
      check(close(vec[0], 0.5) && close(vec[1], root2 / 2) && close(vec[2], 0.5), "symmetric: eigenvector");
    }
  }

  // Not symmetric: [[2, 1], [0, 1]] has eigenvector (1, 0) for eigenvalue 2,
  // and its transpose [[2, 0], [1, 1]] has (1, 1) / sqrt(2), so the two
  // layouts of the same array differ.
  const std::vector<double> asym = {2, 1, 0, 1};
  for (int threads : {1, 2}) {
    powerit::Options opt;
    opt.num_threads = threads;

    std::mt19937_64 rng(7);
    std::vector<double> vec(2);
    auto res = powerit::compute(2, asym.data(), true, vec.data(), rng, opt);
    orient(vec);
    check(close(res.value, 2) && close(vec[0], 1) && close(vec[1], 0), "row-major array");

    std::mt19937_64 rng2(7);
    res = powerit::compute(2, asym.data(), false, vec.data(), rng2, opt);
    orient(vec);
    check(close(res.value, 2) && close(vec[0], 1 / root2) && close(vec[1], 1 / root2), "column-major array");
  }

  // Float data, with the starting vector supplied.
  {
    const std::vector<float> m = {3, 0, 0, 1};
    std::vector<float> vec = {1, 1};
    auto res = powerit::compute(2, m.data(), true, vec.data(), powerit::Options());
    check(std::fabs(res.value - 3.0f) < 1e-4f && std::fabs(vec[0]) > 0.9999f, "float, given starting vector");
  }

  // compute_core with a user multiply: diag(5, 1, 1).
  {
    std::vector<double> vec = {1, 1, 1};
    auto res = powerit::compute_core(3, [](std::vector<double>& buf, const double* v) {
      buf[0] = 5 * v[0];
      buf[1] = v[1];
      buf[2] = v[2];
    }, vec.data(), powerit::Options());
    check(close(res.value, 5) && close(std::fabs(vec[0]), 1) && close(vec[1], 0) && close(vec[2], 0), "compute_core");
  }

  // Too few iterations: not converged.
  {
    std::vector<double> vec = {1, 0, 1};
    powerit::Options opt;
    opt.iterations = 1;
    auto res = powerit::compute(3, sym.data(), true, vec.data(), opt);
    check(res.iterations == -1, "iteration limit reports -1");
  }

  // fill_starting_vector: unit length, deterministic for a fixed seed.
  {
    std::mt19937_64 a(1), b(1);
    std::vector<double> x(5), y(5);
    powerit::fill_starting_vector(5, x.data(), a);
    powerit::fill_starting_vector(5, y.data(), b);
    double ss = 0;
    for (double v : x) ss += v * v;
    check(close(ss, 1, 1e-12) && x == y, "starting vector is unit length and reproducible");
  }

  if (failures) return 1;
  std::printf("ltla-powerit OK\n");
  return 0;
}
