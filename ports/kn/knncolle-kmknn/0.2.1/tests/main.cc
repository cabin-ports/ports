// Consumer test for cabin-ports/knncolle-kmknn: KMKNN searches by index, by
// query vector and by range over five points on a line, checked against
// hand-computed neighbors; then find_nearest_neighbors() on a pseudo-random
// dataset against knncolle's brute-force builder, and a save/load round trip.
#include "knncolle_kmknn/knncolle_kmknn.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <system_error>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

using Euclid = knncolle::EuclideanDistance<double, double>;

}  // namespace

int main() {
  auto metric = std::make_shared<Euclid>();

  // x = 0, 1, 3, 6, 10: every pairwise distance below is distinct.
  const std::vector<double> line = {0, 1, 3, 6, 10};
  knncolle::SimpleMatrix<int, double> small(1, 5, line.data());
  knncolle_kmknn::KmknnBuilder<int, double, double> builder(metric, metric);
  auto index = builder.build_unique(small);
  check(index->num_dimensions() == 1 && index->num_observations() == 5, "shape");

  auto searcher = index->initialize();
  std::vector<int> ids;
  std::vector<double> dists;

  searcher->search(0, 2, &ids, &dists);
  check(ids == std::vector<int>({1, 2}) && dists == std::vector<double>({1.0, 3.0}),
        "search by index 0");
  searcher->search(4, 2, &ids, &dists);
  check(ids == std::vector<int>({3, 2}) && dists == std::vector<double>({4.0, 7.0}),
        "search by index 4");

  const double query = 4.0;
  searcher->search(&query, 2, &ids, &dists);
  check(ids == std::vector<int>({2, 3}) && dists == std::vector<double>({1.0, 2.0}),
        "search by query vector");

  check(searcher->can_search_all(), "range search is supported");
  check(searcher->search_all(1, 2.5, &ids, &dists) == 2 &&
            ids == std::vector<int>({0, 2}) && dists == std::vector<double>({1.0, 2.0}),
        "range search around observation 1");

  // 300 points in 4 dimensions from a fixed-seed engine.
  const int ndim = 4, nobs = 300, k = 5;
  std::mt19937 rng(42);
  std::uniform_real_distribution<double> unif(0.0, 10.0);
  std::vector<double> data(static_cast<std::size_t>(ndim) * nobs);
  for (auto& x : data)
    x = unif(rng);
  knncolle::SimpleMatrix<int, double> mat(ndim, nobs, data.data());

  auto kindex = builder.build_unique(mat);
  auto exact = knncolle::BruteforceBuilder<int, double, double>(metric).build_unique(mat);
  auto got = knncolle::find_nearest_neighbors(*kindex, k, 2);
  auto want = knncolle::find_nearest_neighbors(*exact, k);
  check(got == want && got.size() == nobs && got[0].size() == k,
        "find_nearest_neighbors matches brute force");

  auto ks = kindex->initialize();
  auto es = exact->initialize();
  bool same_counts = true;
  int total = 0;
  for (int i = 0; i < nobs; ++i) {
    const int c = ks->search_all(i, 2.0, nullptr, nullptr);
    same_counts = same_counts && c == es->search_all(i, 2.0, nullptr, nullptr);
    total += c;
  }
  check(same_counts && total > 0, "range counts match brute force");

  // Saving the index and loading it back gives the same neighbors.
  std::random_device seed;
  std::filesystem::path dir;
  do
    dir = std::filesystem::temp_directory_path() / ("knncolle-kmknn-test-" + std::to_string(seed()));
  while (!std::filesystem::create_directory(dir));
  kindex->save(dir);

  knncolle::register_load_euclidean_distance<double, double>();
  knncolle::load_prebuilt_registry<int, double, double>()[knncolle_kmknn::kmknn_prebuilt_save_name] =
      [](const std::filesystem::path& path) {
        return knncolle_kmknn::load_kmknn_prebuilt<int, double, double>(path);
      };
  auto reloaded = knncolle::load_prebuilt_unique<int, double, double>(dir);
  check(reloaded->num_observations() == nobs && reloaded->num_dimensions() == ndim,
        "reloaded shape");
  check(knncolle::find_nearest_neighbors(*reloaded, k) == want,
        "reloaded index finds the same neighbors");
  std::error_code ignored;
  std::filesystem::remove_all(dir, ignored);

  if (failures == 0)
    std::printf("OK\n");
  return failures != 0;
}
