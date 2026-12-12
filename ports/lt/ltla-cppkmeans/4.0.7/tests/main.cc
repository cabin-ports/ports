// Consumer test for cabin-ports/ltla-cppkmeans: three well-separated
// groups of three points clustered with each initializer and refiner, then
// the assignments, sizes, centers and within-cluster sums of squares are
// checked.
#include <kmeans/kmeans.hpp>

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

bool near(double a, double b) { return std::fabs(a - b) < 1e-9; }

// Column-major 2 x 9: groups around (0,0), (10,10) and (20,0), with means
// (1/3,1/3), (31/3,31/3) and (61/3,1/3).
const std::vector<double> data{0, 0, 0, 1, 1, 0, 10, 10, 10, 11, 11, 10, 20, 0, 20, 1, 21, 0};
const double expected[3][2] = {{1.0 / 3, 1.0 / 3}, {31.0 / 3, 31.0 / 3}, {61.0 / 3, 1.0 / 3}};

using Mat = kmeans::SimpleMatrix<int, double>;
using Init = kmeans::Initialize<int, double, int, double>;
using Ref = kmeans::Refine<int, double, int, double>;

// The cluster labels may be permuted, so check the grouping and then match
// each group's center and WCSS to its expected values.
void check_result(const Mat& mat, const Init& init, const Ref& ref, const char* what) {
  auto res = kmeans::compute(mat, init, ref, 3);
  check(res.details.status == 0, what);
  check(res.clusters.size() == 9 && res.centers.size() == 6, what);
  check(res.details.sizes == std::vector<int>({3, 3, 3}), what);
  std::vector<double> wcss(3);
  kmeans::compute_wcss(mat, 3, res.centers.data(), res.clusters.data(), wcss.data());
  for (int g = 0; g < 3; ++g) {
    int c = res.clusters[3 * g];
    check(res.clusters[3 * g + 1] == c && res.clusters[3 * g + 2] == c, what);
    check(near(res.centers[2 * c], expected[g][0]) && near(res.centers[2 * c + 1], expected[g][1]), what);
    check(near(wcss[c], 4.0 / 3), what);
    for (int h = 0; h < g; ++h) check(res.clusters[3 * h] != c, what);
  }
}

}

int main() {
  Mat mat(2, 9, data.data());

  check_result(mat, kmeans::InitializeKmeanspp<int, double, int, double>(),
               kmeans::RefineHartiganWong<int, double, int, double>(), "kmeans++ + Hartigan-Wong");
  check_result(mat, kmeans::InitializeKmeanspp<int, double, int, double>(),
               kmeans::RefineLloyd<int, double, int, double>(), "kmeans++ + Lloyd");
  check_result(mat, kmeans::InitializeVariancePartition<int, double, int, double>(),
               kmeans::RefineHartiganWong<int, double, int, double>(), "variance partition + Hartigan-Wong");

  // Fixed starting centers, one off a true center in each group: both
  // refiners must keep the labels in the order of the supplied centers.
  for (int lloyd = 0; lloyd < 2; ++lloyd) {
    std::vector<double> centers{0, 1, 10, 11, 20, 1};
    std::vector<int> clusters(9);
    kmeans::InitializeNone<int, double, int, double> none;
    kmeans::RefineHartiganWong<int, double, int, double> hw;
    kmeans::RefineLloyd<int, double, int, double> ll;
    const Ref& ref = lloyd ? static_cast<const Ref&>(ll) : static_cast<const Ref&>(hw);
    auto det = kmeans::compute(mat, none, ref, 3, centers.data(), clusters.data());
    const char* what = lloyd ? "fixed centers + Lloyd" : "fixed centers + Hartigan-Wong";
    check(det.status == 0 && det.sizes == std::vector<int>({3, 3, 3}), what);
    for (int i = 0; i < 9; ++i) check(clusters[i] == i / 3, what);
    for (int g = 0; g < 3; ++g) {
      check(near(centers[2 * g], expected[g][0]) && near(centers[2 * g + 1], expected[g][1]), what);
    }
  }

  // Random initialization must still produce a valid labelling of all points.
  auto rnd = kmeans::compute(mat, kmeans::InitializeRandom<int, double, int, double>(),
                             kmeans::RefineLloyd<int, double, int, double>(), 3);
  int total = 0;
  for (int s : rnd.details.sizes) total += s;
  check(total == 9, "random initialization sizes");
  for (int c : rnd.clusters) check(c >= 0 && c < 3, "random initialization labels");

  if (failures == 0) std::printf("ok\n");
  return failures == 0 ? 0 : 1;
}
