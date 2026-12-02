#include "engine.h"
#include "mpiutils.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__,      \
                   __LINE__, #cond);                                   \
      std::exit(1);                                                    \
    }                                                                  \
  } while (0)

namespace {

// Dyadic values throughout, so exact comparison is sound.
const gasol::RangePairs kRanges = {{0.0, 1.0}, {1.0, 2.0}};

double product(const gasol::Individual &indv) {
  return indv.solution()[0] * indv.solution()[1];
}

double peak(const gasol::Individual &indv) {
  const double x = indv.solution()[0];
  return -(x - 3.0) * (x - 3.0);
}

void individual() {
  std::vector<double> solution = {1.0, 1.75};
  gasol::Individual indv(solution, kRanges, {0.1, 0.2});

  CHECK((indv.geneLengths() == std::vector<int>{3, 2}));
  CHECK((indv.geneBreakPts() == gasol::GeneBreakPts{{0, 2}, {3, 4}}));
  CHECK(indv.precisionLoss());
  CHECK((indv.originalPrecisions() == std::vector<double>{0.1, 0.2}));
  CHECK((indv.precisions() == std::vector<double>{0.125, 0.25}));
  CHECK((indv.chromsome() == std::vector<bool>{1, 1, 1, 1, 0}));
  CHECK((indv.solution() == std::vector<double>{1.0, 1.75}));

  indv.flipGeneBit(2);
  CHECK((indv.chromsome() == std::vector<bool>{1, 1, 0, 1, 0}));
  CHECK((indv.solution() == std::vector<double>{1.0, 1.75}));
  indv.updateSolution();
  CHECK((indv.solution() == std::vector<double>{0.875, 1.75}));
  CHECK((indv.oriSolution() == std::vector<double>{1.0, 1.75}));

  // Precisions that divide the range into a power of two are kept.
  std::vector<double> exact = {0.5, 2.0};
  gasol::Individual dyadic(exact, kRanges, {0.125, 0.25});
  CHECK(!dyadic.precisionLoss());
  CHECK((dyadic.chromsome() == std::vector<bool>{0, 1, 1, 1, 1}));
  CHECK((dyadic.solution() == exact));
}

void operators() {
  std::vector<double> sa = {1.0, 1.75}, sb = {0.5, 2.0};
  const std::vector<double> precisions = {0.125, 0.25};
  gasol::Individual a(sa, kRanges, precisions), b(sb, kRanges, precisions);

  // A mutation probability of 1 flips every bit whatever the seed.
  gasol::FlipBitMutation mutation(1.0);
  gasol::Individual flipped = a;
  mutation.mutate(flipped);
  CHECK((flipped.chromsome() == std::vector<bool>{0, 0, 0, 0, 1}));
  CHECK((flipped.solution() == std::vector<double>{0.125, 1.5}));

  // A crossover probability of 1 swaps the differing bits whatever the seed.
  gasol::UniformCrossover crossover(1.0);
  gasol::Parents parents(&a, &b);
  auto children = crossover.cross(parents);
  CHECK(children.first.chromsome() == b.chromsome());
  CHECK(children.second.chromsome() == a.chromsome());
}

void population() {
  std::vector<double> s1 = {1.0, 1.75}, s2 = {0.875, 1.5}, s3 = {0.5, 2.0};
  const std::vector<double> precisions = {0.125, 0.25};
  std::vector<gasol::Individual> indvs = {
      gasol::Individual(s1, kRanges, precisions),
      gasol::Individual(s2, kRanges, precisions),
      gasol::Individual(s3, kRanges, precisions)};
  gasol::Population pop(indvs, &product);

  CHECK(pop.size() == 3);
  CHECK((pop.allFitVals() == std::vector<double>{1.75, 1.3125, 1.0}));
  CHECK((pop.bestIndv().solution() == s1));
  CHECK((pop.worstIndv().solution() == s3));

  pop.updateIndividuals({indvs[2], indvs[1], indvs[1]});
  CHECK((pop.bestIndv().solution() == s2));
  CHECK((pop.worstIndv().solution() == s3));
}

// Holds for every random seed: Engine::run keeps the best individual
// (engine.cpp:108), and every solution is a decoded gene (individual.cpp,
// __binToDec), which lies in (0, 10].
void engine() {
  const gasol::RangePairs ranges = {{0.0, 10.0}};
  std::vector<gasol::Individual> indvs;
  for (int i = 0; i < 50; ++i) {
    indvs.emplace_back(ranges, std::vector<double>{0.001});
  }
  gasol::Population pop(indvs, &peak);
  gasol::RouletteWheelSelection selection;
  gasol::UniformCrossover crossover(0.8, 0.5);
  gasol::FlipBitMutation mutation(0.1);
  gasol::Engine engine(pop, selection, crossover, mutation);

  const double before = peak(pop.bestIndv());
  gasol::MPIUtils::init();
  engine.run(20);
  gasol::MPIUtils::finalize();

  CHECK(engine.population().size() == 50);
  CHECK(engine.population().indvs().size() == 50);
  CHECK(peak(engine.population().bestIndv()) >= before);
  for (const gasol::Individual &indv : engine.population().indvs()) {
    CHECK(indv.chromsome().size() == 13);
    CHECK(indv.solution()[0] > 0.0 && indv.solution()[0] <= 10.0);
  }
}

}  // namespace

int main() {
  individual();
  operators();
  population();
  engine();
  return 0;
}
