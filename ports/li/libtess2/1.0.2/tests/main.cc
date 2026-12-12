#include <cmath>
#include <cstdio>

#include <tesselator.h>

static int failures;

#define CHECK(cond)                                          \
	do {                                                     \
		if (!(cond)) {                                       \
			std::printf("%s:%d: %s\n", __FILE__, __LINE__, #cond); \
			++failures;                                      \
		}                                                    \
	} while (0)

int main()
{
	// 3x3 square with a 1x1 hole: V + 2h - 2 = 8 triangles over area 8.
	static const TESSreal outer[] = {0, 0, 3, 0, 3, 3, 0, 3};
	static const TESSreal hole[] = {1, 1, 1, 2, 2, 2, 2, 1};
	TESStesselator* t = tessNewTess(nullptr);
	CHECK(t != nullptr);
	tessAddContour(t, 2, outer, sizeof(TESSreal) * 2, 4);
	tessAddContour(t, 2, hole, sizeof(TESSreal) * 2, 4);
	CHECK(tessTesselate(t, TESS_WINDING_ODD, TESS_POLYGONS, 3, 2, nullptr) == 1);
	CHECK(tessGetVertexCount(t) == 8);
	const int n = tessGetElementCount(t);
	CHECK(n == 8);

	const TESSreal* v = tessGetVertices(t);
	const TESSindex* e = tessGetElements(t);
	double area = 0;
	for (int i = 0; i < n; ++i) {
		const TESSindex* tri = e + i * 3;
		CHECK(tri[0] != TESS_UNDEF && tri[1] != TESS_UNDEF && tri[2] != TESS_UNDEF);
		double ax = v[tri[0] * 2], ay = v[tri[0] * 2 + 1];
		double bx = v[tri[1] * 2], by = v[tri[1] * 2 + 1];
		double cx = v[tri[2] * 2], cy = v[tri[2] * 2 + 1];
		area += std::fabs((bx - ax) * (cy - ay) - (cx - ax) * (by - ay)) / 2;
	}
	CHECK(std::fabs(area - 8.0) < 1e-5);
	tessDeleteTess(t);

	if (failures == 0)
		std::puts("ok");
	return failures != 0;
}
