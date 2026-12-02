// Consumer test for cabin-ports/knncolle-hnsw: HNSW searches by observation
// index and by query vector under Euclidean, squared Euclidean and Manhattan
// distances, checked against hand-computed neighbors and knncolle's
// brute-force builder (except for squared Euclidean, which knncolle lacks).
//
// HNSW is approximate in general, but exact here: with 5 observations, the
// default M = 16 exceeds the 4 candidates of any insertion, so
// getNeighborsByHeuristic2 returns them all unpruned (hnswalg.h:446) and
// every base-layer node links to every other; a base-layer search with ef =
// max(10, k) (hnswalg.h:1308) then never fills its result list and visits
// every node.  The graph depends on a fixed seed (hnswalg.h:94).
#include "knncolle_hnsw/knncolle_hnsw.hpp"

#include <cmath>
#include <cstddef>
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

struct Result {
  std::vector<int> indices;
  std::vector<double> distances;
};

bool same(const Result& got, const Result& want) {
  if (got.indices != want.indices || got.distances.size() != want.distances.size())
    return false;
  for (std::size_t i = 0; i < got.distances.size(); ++i)
    if (!(std::abs(got.distances[i] - want.distances[i]) <= 1e-6 * (1 + std::abs(want.distances[i]))))
      return false;  // also rejects NaN
  return true;
}

// Five observations on the x axis at 0, 1, 3, 7 and 12, stored as
// (dimension x observation) columns.  Every observation's distances to the
// others are distinct, under each metric.
const std::vector<double> points = {0, 0, 1, 0, 3, 0, 7, 0, 12, 0};

// Queries off and on the line, also without distance ties.
const double query_on[2] = {5.5, 0};
const double query_off[2] = {7, 2};

Result by_index(knncolle::Searcher<int, double, double>& s, int i, int k) {
  Result r;
  s.search(i, k, &r.indices, &r.distances);
  return r;
}

Result by_query(knncolle::Searcher<int, double, double>& s, const double* q, int k) {
  Result r;
  s.search(q, k, &r.indices, &r.distances);
  return r;
}

struct Expected {
  const char* name;
  std::shared_ptr<const knncolle::DistanceMetric<double, double>> brute_metric;
  knncolle_hnsw::DistanceConfig<double, float> config;
  std::vector<Result> by_index;  // k = 2, for each observation
  Result on, off;                // k = 3
};

void run(const Expected& e) {
  knncolle::SimpleMatrix<int, double> mat(2, 5, points.data());
  knncolle_hnsw::HnswBuilder<int, double, double> hnsw(e.config);
  auto h = hnsw.build_unique(mat);
  check(h->num_observations() == 5 && h->num_dimensions() == 2, e.name);

  auto hs = h->initialize();
  for (int i = 0; i < 5; ++i)
    check(same(by_index(*hs, i, 2), e.by_index[i]), e.name);
  check(same(by_query(*hs, query_on, 3), e.on), e.name);
  check(same(by_query(*hs, query_off, 3), e.off), e.name);

  if (e.brute_metric) {
    auto b = knncolle::BruteforceBuilder<int, double, double>(e.brute_metric).build_unique(mat);
    auto bs = b->initialize();
    for (int i = 0; i < 5; ++i)
      check(same(by_index(*bs, i, 2), e.by_index[i]), e.name);
    check(same(by_query(*bs, query_on, 3), e.on), e.name);
    check(same(by_query(*bs, query_off, 3), e.off), e.name);
  }

  // The searcher is reusable and k larger than the others is capped.
  check(by_index(*hs, 0, 10).indices == std::vector<int>({1, 2, 3, 4}), e.name);
  check(by_query(*hs, query_on, 10).indices == std::vector<int>({3, 2, 1, 0, 4}), e.name);
}

}  // namespace

int main() {
  // Hand-computed from the coordinates above.
  run({"Euclidean",
       std::make_shared<knncolle::EuclideanDistance<double, double>>(),
       knncolle_hnsw::configure_euclidean_distance<double>(),
       {{{1, 2}, {1, 3}}, {{0, 2}, {1, 2}}, {{1, 0}, {2, 3}}, {{2, 4}, {4, 5}}, {{3, 2}, {5, 9}}},
       {{3, 2, 1}, {1.5, 2.5, 4.5}},
       {{3, 2, 4}, {2, std::sqrt(20.0), std::sqrt(29.0)}}});

  knncolle_hnsw::DistanceConfig<double, float> squared;
  squared.create = [](std::size_t dim) -> hnswlib::SpaceInterface<float>* {
    return new knncolle_hnsw::SquaredEuclideanDistance<float>(dim);
  };
  squared.normalize_method = knncolle_hnsw::DistanceNormalizeMethod::NONE;
  run({"squared Euclidean",
       nullptr,  // knncolle has no squared metric
       squared,
       {{{1, 2}, {1, 9}}, {{0, 2}, {1, 4}}, {{1, 0}, {4, 9}}, {{2, 4}, {16, 25}}, {{3, 2}, {25, 81}}},
       {{3, 2, 1}, {2.25, 6.25, 20.25}},
       {{3, 2, 4}, {4, 20, 29}}});

  run({"Manhattan",
       std::make_shared<knncolle::ManhattanDistance<double, double>>(),
       knncolle_hnsw::configure_manhattan_distance<double>(),
       {{{1, 2}, {1, 3}}, {{0, 2}, {1, 2}}, {{1, 0}, {2, 3}}, {{2, 4}, {4, 5}}, {{3, 2}, {5, 9}}},
       {{3, 2, 1}, {1.5, 2.5, 4.5}},
       {{3, 2, 4}, {2, 6, 7}}});

  if (failures == 0)
    std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
