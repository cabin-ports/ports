#include <irlba/irlba.hpp>

#include <Eigen/Dense>

#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

// Deterministic 40x25 matrix: three well-separated rank-one terms plus a
// small dense perturbation, so the top three singular values are distinct.
Eigen::MatrixXd test_matrix() {
  const Eigen::Index nr = 40, nc = 25;
  const double strength[3] = {100, 50, 25};
  Eigen::MatrixXd m(nr, nc);
  for (Eigen::Index i = 0; i < nr; ++i) {
    for (Eigen::Index j = 0; j < nc; ++j) {
      double x = 0.1 * std::sin(1.0 + 7.0 * i + 13.0 * j);
      for (int k = 0; k < 3; ++k)
        x += strength[k] * std::sin((k + 1) * (i + 1) * 0.37) * std::cos((k + 2) * (j + 1) * 0.29) / 10.0;
      m(i, j) = x;
    }
  }
  return m;
}

irlba::Options<> tight() {
  irlba::Options<> opt;
  opt.convergence_tolerance = 1e-10;
  return opt;
}

void check_triplets(const Eigen::MatrixXd& m, const Eigen::MatrixXd& u, const Eigen::MatrixXd& v,
                    const Eigen::VectorXd& d, const Eigen::VectorXd& exact, const char* what) {
  const Eigen::Index n = 3;
  check(d.size() == n && u.rows() == m.rows() && u.cols() == n && v.rows() == m.cols() && v.cols() == n, what);
  check((d.head(n) - exact.head(n)).cwiseAbs().maxCoeff() < 1e-6 * exact(0), what);
  // m v_i = d_i u_i identifies each triplet and rules out sign-agnostic
  // errors; the columns must also be orthonormal.
  check((m * v - u * d.asDiagonal()).cwiseAbs().maxCoeff() < 1e-5 * exact(0), what);
  check((v.transpose() * v - Eigen::MatrixXd::Identity(n, n)).cwiseAbs().maxCoeff() < 1e-8, what);
  check((u.transpose() * u - Eigen::MatrixXd::Identity(n, n)).cwiseAbs().maxCoeff() < 1e-8, what);
}

}  // namespace

int main() {
  const Eigen::MatrixXd m = test_matrix();
  const Eigen::VectorXd exact = Eigen::JacobiSVD<Eigen::MatrixXd>(m).singularValues();

  // The IRLBA iterations proper: 3 < 25 / 2 and 25 >= 6, so no exact fallback.
  const auto res = irlba::compute_simple(m, 3, tight());
  check(res.metrics.converged, "compute_simple converges");
  check(res.metrics.multiplications > 0, "compute_simple runs IRLBA iterations");
  check_triplets(m, res.U, res.V, res.D, exact, "compute_simple triplets");

  // The Matrix interface with a dense matrix wrapper gives the same values.
  irlba::SimpleMatrix<Eigen::VectorXd, Eigen::MatrixXd, const Eigen::MatrixXd*> wrapped(&m);
  const auto res2 = irlba::compute<Eigen::MatrixXd, Eigen::VectorXd>(wrapped, 3, tight());
  check(res2.metrics.converged, "compute converges");
  check_triplets(m, res2.U, res2.V, res2.D, exact, "compute triplets");

  // Sparse input on several threads (subpar's std::thread scheme).
  std::vector<double> values;
  std::vector<int> indices, pointers(1, 0);
  for (Eigen::Index j = 0; j < m.cols(); ++j) {
    for (Eigen::Index i = 0; i < m.rows(); ++i) {
      if (std::abs(m(i, j)) > 1) {
        values.push_back(m(i, j));
        indices.push_back(static_cast<int>(i));
      }
    }
    pointers.push_back(static_cast<int>(values.size()));
  }
  Eigen::MatrixXd thresholded = m;
  thresholded = (m.array().abs() > 1).select(m, 0.0);
  const Eigen::VectorXd exact_sparse = Eigen::JacobiSVD<Eigen::MatrixXd>(thresholded).singularValues();
  for (int nt : {1, 3}) {
    irlba::ParallelSparseMatrix<Eigen::VectorXd, Eigen::MatrixXd, std::vector<double>, std::vector<int>, std::vector<int>>
        sp(m.rows(), m.cols(), values, indices, pointers, true, nt);
    const auto res3 = irlba::compute<Eigen::MatrixXd, Eigen::VectorXd>(sp, 3, tight());
    check(res3.metrics.converged, "sparse converges");
    check_triplets(thresholded, res3.U, res3.V, res3.D, exact_sparse, "sparse triplets");
  }

  // PCA: variances are the squared singular values of the centered matrix over n - 1.
  const Eigen::MatrixXd centered = m.rowwise() - m.colwise().mean();
  const Eigen::VectorXd sv = Eigen::JacobiSVD<Eigen::MatrixXd>(centered).singularValues();
  const auto pc = irlba::pca(m, true, false, 3, tight());
  check(pc.metrics.converged, "pca converges");
  check(pc.scores.rows() == m.rows() && pc.scores.cols() == 3, "pca scores shape");
  check(pc.rotation.rows() == m.cols() && pc.rotation.cols() == 3, "pca rotation shape");
  for (int k = 0; k < 3; ++k)
    check(std::abs(pc.variances(k) - sv(k) * sv(k) / (m.rows() - 1)) < 1e-6 * sv(0) * sv(0), "pca variances");
  check((pc.scores - centered * pc.rotation).cwiseAbs().maxCoeff() < 1e-5 * sv(0), "pca scores = centered * rotation");

  // Small matrices take the exact SVD path (smaller dimension < 6).
  Eigen::MatrixXd small(4, 4);
  small << 4, 0, 0, 0, 0, 3, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1;
  const auto res4 = irlba::compute_simple(small, 2, irlba::Options<>());
  check(res4.metrics.converged && res4.metrics.multiplications == 0, "exact path");
  check(std::abs(res4.D(0) - 4) < 1e-12 && std::abs(res4.D(1) - 3) < 1e-12, "exact singular values");

  // A request above the smaller dimension throws, or is capped on request.
  bool threw = false;
  try {
    irlba::compute_simple(small, 5, irlba::Options<>());
  } catch (const std::runtime_error&) {
    threw = true;
  }
  check(threw, "too many requested values throws");
  irlba::Options<> capped;
  capped.cap_number = true;
  check(irlba::compute_simple(small, 5, capped).D.size() == 4, "cap_number caps the request");

  if (failures == 0)
    std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
