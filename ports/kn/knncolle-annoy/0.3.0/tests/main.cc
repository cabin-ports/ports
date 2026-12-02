// Consumer test for cabin-ports/knncolle-annoy: Annoy searches by index and
// by query vector over five points on a line, checked against hand-computed
// neighbors, and find_nearest_neighbors() against knncolle's brute-force
// builder.  The five points fit in one Annoy leaf (at four dimensions a
// node holds six items), so the approximate search is exact here.
#include "knncolle_annoy/knncolle_annoy.hpp"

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

}  // namespace

int main() {
  // Column-major, 4 dimensions x 5 observations: x = 0, 1, 3, 8, 12 (no equal distances).
  std::vector<double> data(20, 0.0);
  const double xs[] = {0, 1, 3, 8, 12};
  for (int i = 0; i < 5; ++i)
    data[4 * i] = xs[i];
  knncolle::SimpleMatrix<int, double> mat(4, 5, data.data());

  knncolle_annoy::AnnoyBuilder<int, double, double, Annoy::Euclidean> builder;
  auto index = builder.build_unique(mat);
  check(index->num_dimensions() == 4 && index->num_observations() == 5, "dimensions");

  auto searcher = index->initialize();
  std::vector<int> ids;
  std::vector<double> dists;

  searcher->search(0, 2, &ids, &dists);
  check(ids == std::vector<int>({1, 2}) && dists == std::vector<double>({1.0, 3.0}),
        "search by index 0");

  searcher->search(4, 1, &ids, &dists);
  check(ids == std::vector<int>({3}) && dists == std::vector<double>({4.0}), "search by index 4");

  const std::vector<double> query = {5, 0, 0, 0};
  searcher->search(query.data(), 2, &ids, &dists);
  check(ids == std::vector<int>({2, 3}) && dists == std::vector<double>({2.0, 3.0}),
        "search by query vector");

  auto exact = knncolle::BruteforceBuilder<int, double, double>(
                   std::make_shared<knncolle::EuclideanDistance<double, double>>())
                   .build_unique(mat);
  auto got = knncolle::find_nearest_neighbors(*index, 2);
  auto want = knncolle::find_nearest_neighbors(*exact, 2);
  check(got == want, "find_nearest_neighbors matches brute force");
  check(got[2].size() == 2 && got[2][0].first == 1 && got[2][1].first == 0,
        "neighbors of observation 2");

  if (failures == 0)
    std::printf("OK\n");
  return failures != 0;
}
