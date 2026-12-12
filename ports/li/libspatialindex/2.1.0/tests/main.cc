#include <spatialindex/SpatialIndex.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

using namespace SpatialIndex;

namespace {

struct IdVisitor : IVisitor {
  std::vector<id_type> ids;
  void visitNode(const INode&) override {}
  void visitData(const IData& d) override { ids.push_back(d.getIdentifier()); }
  void visitData(std::vector<const IData*>&) override {}
};

#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                   \
    }                                                             \
  } while (0)

}  // namespace

int main() {
  std::unique_ptr<IStorageManager> sm(StorageManager::createNewMemoryStorageManager());
  id_type indexId;
  std::unique_ptr<ISpatialIndex> tree(
      RTree::createNewRTree(*sm, 0.7, 10, 10, 2, RTree::RV_RSTAR, indexId));

  for (int i = 0; i < 10; ++i) {
    for (int j = 0; j < 10; ++j) {
      double lo[2] = {double(i), double(j)};
      double hi[2] = {i + 1.0, j + 1.0};
      tree->insertData(0, nullptr, Region(lo, hi, 2), 10 * i + j);
    }
  }
  CHECK(tree->isIndexValid());

  double lo[2] = {2.5, 2.5}, hi[2] = {4.5, 4.5};
  IdVisitor v;
  tree->intersectsWithQuery(Region(lo, hi, 2), v);
  std::sort(v.ids.begin(), v.ids.end());
  const std::vector<id_type> expected = {22, 23, 24, 32, 33, 34, 42, 43, 44};
  CHECK(v.ids == expected);

  double c[2] = {0.2, 0.2};
  IdVisitor nn;
  tree->nearestNeighborQuery(1, Point(c, 2), nn);
  CHECK(nn.ids.size() == 1 && nn.ids[0] == 0);

  CHECK(tree->deleteData(Region(lo, hi, 2), 22) == false);
  double dlo[2] = {2, 2}, dhi[2] = {3, 3};
  CHECK(tree->deleteData(Region(dlo, dhi, 2), 22));
  IdVisitor after;
  tree->intersectsWithQuery(Region(lo, hi, 2), after);
  CHECK(after.ids.size() == 8);
  return 0;
}
