// Consumer test for cabin-ports/libscran-umappp: UMAP on three well-separated
// clusters in 5 dimensions, checking that the embedding separates them, that
// a rerun with the same seeds gives the same bits, that another seed does
// not, that stopping at an epoch limit and resuming equals one run, and that
// two optimization threads give the single-thread embedding exactly.
#include "umappp/umappp.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

const int ndim = 5;
const int per_cluster = 30;
const int nobs = 3 * per_cluster;

// Column-major ndim x nobs; cluster c is centered at 20*c on every axis with
// a deterministic noise in [-1, 1) from a linear congruential generator.
std::vector<double> make_data() {
  std::vector<double> data(static_cast<std::size_t>(ndim) * nobs);
  std::uint32_t state = 12345;
  for (int i = 0; i < nobs; ++i) {
    for (int d = 0; d < ndim; ++d) {
      state = state * 1664525u + 1013904223u;
      double noise = static_cast<double>(state >> 8) / 8388608.0 - 1.0;
      data[static_cast<std::size_t>(i) * ndim + d] = 20.0 * (i / per_cluster) + noise;
    }
  }
  return data;
}

// Embeds with the exact VP-tree search, optionally stopping at an epoch first.
std::vector<double> embed(const umappp::Options& opt, int stop_at = -1) {
  auto data = make_data();
  knncolle::VptreeBuilder<int, double, double> builder(
      std::make_shared<knncolle::EuclideanDistance<double, double> >());
  std::vector<double> emb(2 * nobs);
  auto status = umappp::initialize(ndim, nobs, data.data(), builder, 2, emb.data(), opt);
  check(status.epoch() == 0, "epoch before running");
  if (stop_at >= 0) {
    status.run(emb.data(), stop_at);
    check(status.epoch() == stop_at, "epoch after the limit");
  }
  status.run(emb.data());
  check(status.epoch() == status.num_epochs(), "epoch after the full run");
  check(status.num_epochs() == *opt.num_epochs, "num_epochs from the option");
  return emb;
}

double dist(const std::vector<double>& e, int a, int b) {
  return std::hypot(e[2 * a] - e[2 * b], e[2 * a + 1] - e[2 * b + 1]);
}

}

int main() {
  umappp::Options opt;
  opt.num_epochs = 100;

  auto emb = embed(opt);
  check(std::all_of(emb.begin(), emb.end(), [](double x) { return std::isfinite(x); }),
        "finite coordinates");

  // The largest distance inside a cluster must stay below the smallest one
  // between clusters.
  double within = 0, between = 1e300;
  for (int a = 0; a < nobs; ++a) {
    for (int b = 0; b < a; ++b) {
      double d = dist(emb, a, b);
      if (a / per_cluster == b / per_cluster) within = std::max(within, d);
      else between = std::min(between, d);
    }
  }
  std::printf("within %g, between %g\n", within, between);
  check(within < between, "clusters separate in the embedding");

  check(embed(opt) == emb, "same seeds, same embedding");
  check(embed(opt, 40) == emb, "stop at epoch 40 and resume equals one run");

  umappp::Options other = opt;
  other.optimize_seed = opt.optimize_seed + 1;
  check(embed(other) != emb, "another optimize seed changes the embedding");

  umappp::Options threaded = opt;
  threaded.num_threads_optimize = 2;
  check(embed(threaded) == emb, "two optimization threads equal one");

  if (failures == 0) std::printf("OK\n");
  return failures == 0 ? 0 : 1;
}
