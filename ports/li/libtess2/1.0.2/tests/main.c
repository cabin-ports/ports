#include <math.h>
#include <stdio.h>

#include <tesselator.h>

static int failures;

#define CHECK(cond)                                         \
	do {                                                    \
		if (!(cond)) {                                      \
			printf("%s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                     \
		}                                                   \
	} while (0)

static double tri_area(const TESSreal* v, const TESSindex* t)
{
	double ax = v[t[0] * 2], ay = v[t[0] * 2 + 1];
	double bx = v[t[1] * 2], by = v[t[1] * 2 + 1];
	double cx = v[t[2] * 2], cy = v[t[2] * 2 + 1];
	return fabs((bx - ax) * (cy - ay) - (cx - ax) * (by - ay)) / 2;
}

static void triangulate_square(int delaunay)
{
	static const TESSreal sq[] = {0, 0, 1, 0, 1, 1, 0, 1};
	TESStesselator* t = tessNewTess(NULL);
	const TESSreal* v;
	const TESSindex* e;
	double area = 0;
	int i, seen = 0;

	CHECK(t != NULL);
	tessSetOption(t, TESS_CONSTRAINED_DELAUNAY_TRIANGULATION, delaunay);
	tessAddContour(t, 2, sq, sizeof(TESSreal) * 2, 4);
	CHECK(tessTesselate(t, TESS_WINDING_ODD, TESS_POLYGONS, 3, 2, NULL) == 1);
	CHECK(tessGetVertexCount(t) == 4);
	CHECK(tessGetElementCount(t) == 2);

	v = tessGetVertices(t);
	e = tessGetElements(t);
	for (i = 0; i < 6; ++i) {
		CHECK(e[i] >= 0 && e[i] < 4);
		seen |= 1 << e[i];
	}
	CHECK(seen == 15);
	area = tri_area(v, e) + tri_area(v, e + 3);
	CHECK(fabs(area - 1.0) < 1e-6);
	tessDeleteTess(t);
}

static void union_boundary(void)
{
	static const TESSreal a[] = {0, 0, 1, 0, 1, 1, 0, 1};
	static const TESSreal b[] = {0.5f, 0.5f, 1.5f, 0.5f, 1.5f, 1.5f, 0.5f, 1.5f};
	TESStesselator* t = tessNewTess(NULL);
	const TESSreal* v;
	const TESSindex* e;
	const TESSindex* idx;
	int i, n, undef = 0, origin = 0;
	double area = 0;

	tessAddContour(t, 2, a, sizeof(TESSreal) * 2, 4);
	tessAddContour(t, 2, b, sizeof(TESSreal) * 2, 4);
	CHECK(tessTesselate(t, TESS_WINDING_NONZERO, TESS_BOUNDARY_CONTOURS, 0, 2, NULL) == 1);
	CHECK(tessGetElementCount(t) == 1);
	e = tessGetElements(t);
	CHECK(e[0] == 0 && e[1] == 8);
	n = tessGetVertexCount(t);
	CHECK(n == 8);

	v = tessGetVertices(t);
	idx = tessGetVertexIndices(t);
	for (i = 0; i < n; ++i) {
		if (idx[i] == TESS_UNDEF)
			++undef; /* the two edge crossings */
		else
			++origin;
		area += (double)v[2 * i] * v[2 * ((i + 1) % n) + 1] -
		        (double)v[2 * ((i + 1) % n)] * v[2 * i + 1];
	}
	CHECK(undef == 2 && origin == 6);
	CHECK(fabs(fabs(area) / 2 - 1.75) < 1e-5);
	tessDeleteTess(t);
}

int main(void)
{
	triangulate_square(0);
	triangulate_square(1);
	union_boundary();
	if (failures == 0)
		puts("ok");
	return failures != 0;
}
