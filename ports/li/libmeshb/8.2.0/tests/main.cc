#include <libmeshb8.h>

#include <stdio.h>
#include <stdlib.h>

#define CHECK(c)                                 \
  do {                                           \
    if (!(c)) {                                  \
      fprintf(stderr, "failed: %s\n", #c);       \
      return 1;                                  \
    }                                            \
  } while (0)

static int round_trip(const char *file, int version) {
  char name[1024];
  const char *dir = getenv("TMPDIR");
  int64_t idx;
  int ver, dim, i, ref, a, b, c;
  double x, y, z;

  if (!dir) dir = getenv("TEMP"); /* Windows */
  if (!dir) dir = ".";
  snprintf(name, sizeof name, "%s/%s", dir, file);

  idx = GmfOpenMesh(name, GmfWrite, version, 3);
  CHECK(idx != 0);
  CHECK(GmfSetKwd(idx, GmfVertices, 4) == 1);
  GmfSetLin(idx, GmfVertices, 0.0, 0.0, 0.0, 10);
  GmfSetLin(idx, GmfVertices, 1.0, 0.0, 0.0, 11);
  GmfSetLin(idx, GmfVertices, 1.0, 1.5, 0.0, 12);
  GmfSetLin(idx, GmfVertices, 0.0, 1.5, 0.25, 13);
  CHECK(GmfSetKwd(idx, GmfTriangles, 2) == 1);
  GmfSetLin(idx, GmfTriangles, 1, 2, 3, 100);
  GmfSetLin(idx, GmfTriangles, 1, 3, 4, 200);
  CHECK(GmfCloseMesh(idx) == 1);

  idx = GmfOpenMesh(name, GmfRead, &ver, &dim);
  CHECK(idx != 0);
  CHECK(ver == version);
  CHECK(dim == 3);
  CHECK(GmfStatKwd(idx, GmfVertices) == 4);
  CHECK(GmfStatKwd(idx, GmfTriangles) == 2);
  CHECK(GmfStatKwd(idx, GmfTetrahedra) == 0);
  GmfGotoKwd(idx, GmfVertices);
  for (i = 0; i < 4; i++) {
    CHECK(GmfGetLin(idx, GmfVertices, &x, &y, &z, &ref) == 1);
    CHECK(ref == 10 + i);
    if (i == 2) CHECK(x == 1.0 && y == 1.5 && z == 0.0);
    if (i == 3) CHECK(x == 0.0 && y == 1.5 && z == 0.25);
  }
  GmfGotoKwd(idx, GmfTriangles);
  CHECK(GmfGetLin(idx, GmfTriangles, &a, &b, &c, &ref) == 1);
  CHECK(a == 1 && b == 2 && c == 3 && ref == 100);
  CHECK(GmfGetLin(idx, GmfTriangles, &a, &b, &c, &ref) == 1);
  CHECK(a == 1 && b == 3 && c == 4 && ref == 200);
  CHECK(GmfCloseMesh(idx) == 1);
  remove(name);
  return 0;
}

int main(void) {
  /* version 2 is binary with double coordinates; .mesh is the ASCII form */
  if (round_trip("cc_test.meshb", 2)) return 1;
  if (round_trip("cc_test.mesh", 2)) return 1;
  { int v, d; CHECK(GmfOpenMesh("missing_cc.meshb", GmfRead, &v, &d) == 0); }
  puts("ok");
  return 0;
}
