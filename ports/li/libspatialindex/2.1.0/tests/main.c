#include <spatialindex/capi/sidx_api.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                  \
  do {                                                            \
    if (!(c)) {                                                   \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                   \
    }                                                             \
  } while (0)

int main(void) {
  CHECK(strcmp(SIDX_Version(), "2.1.0") == 0);

  IndexPropertyH p = IndexProperty_Create();
  CHECK(IndexProperty_SetIndexType(p, RT_RTree) == RT_None);
  CHECK(IndexProperty_SetIndexStorage(p, RT_Memory) == RT_None);
  CHECK(IndexProperty_SetDimension(p, 2) == RT_None);
  IndexH idx = Index_Create(p);
  CHECK(idx != NULL);

  double min1[2] = {0, 0}, max1[2] = {1, 1};
  double min2[2] = {2, 2}, max2[2] = {3, 3};
  double min3[2] = {0.5, 0.5}, max3[2] = {2.5, 2.5};
  CHECK(Index_InsertData(idx, 1, min1, max1, 2, NULL, 0) == RT_None);
  CHECK(Index_InsertData(idx, 2, min2, max2, 2, NULL, 0) == RT_None);
  CHECK(Index_InsertData(idx, 3, min3, max3, 2, NULL, 0) == RT_None);

  double qmin[2] = {0.9, 0.9}, qmax[2] = {1.1, 1.1};
  uint64_t n = 0;
  CHECK(Index_Intersects_count(idx, qmin, qmax, 2, &n) == RT_None);
  CHECK(n == 2);

  int64_t *ids = NULL;
  CHECK(Index_Intersects_id(idx, qmin, qmax, 2, &ids, &n) == RT_None);
  CHECK(n == 2);
  CHECK((ids[0] == 1 && ids[1] == 3) || (ids[0] == 3 && ids[1] == 1));
  Index_Free(ids);

  double fmin[2] = {10, 10}, fmax[2] = {11, 11};
  CHECK(Index_Intersects_count(idx, fmin, fmax, 2, &n) == RT_None);
  CHECK(n == 0);

  double pmin[2] = {3.5, 3.5}, pmax[2] = {3.5, 3.5};
  n = 1;
  CHECK(Index_NearestNeighbors_id(idx, pmin, pmax, 2, &ids, &n) == RT_None);
  CHECK(n == 1);
  CHECK(ids[0] == 2);
  Index_Free(ids);

  n = 2;
  CHECK(Index_NearestNeighbors_id(idx, pmin, pmax, 2, &ids, &n) == RT_None);
  CHECK(n == 2);
  CHECK(ids[0] == 2 && ids[1] == 3);
  Index_Free(ids);

  CHECK(Index_DeleteData(idx, 3, min3, max3, 2) == RT_None);
  CHECK(Index_Intersects_count(idx, qmin, qmax, 2, &n) == RT_None);
  CHECK(n == 1);

  double *bmin = NULL, *bmax = NULL;
  uint32_t dim = 0;
  CHECK(Index_GetBounds(idx, &bmin, &bmax, &dim) == RT_None);
  CHECK(dim == 2);
  CHECK(bmin[0] == 0 && bmin[1] == 0 && bmax[0] == 3 && bmax[1] == 3);
  Index_Free(bmin);
  Index_Free(bmax);

  Index_Destroy(idx);
  IndexProperty_Destroy(p);
  return 0;
}
