#include <lttb.hpp>

#include <cstddef>
#include <cstdio>
#include <iterator>
#include <vector>

namespace {

struct Point {
    double t;
    double v;
};

typedef LargestTriangleThreeBuckets<Point, double, &Point::t, &Point::v> Lttb;

int failures = 0;

void expect(const std::vector<Point> &got, const std::vector<Point> &want, const char *what)
{
    bool ok = got.size() == want.size();
    for (std::size_t i = 0; ok && i < got.size(); ++i) {
        ok = got[i].t == want[i].t && got[i].v == want[i].v;
    }
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

Point P(double t, double v)
{
    Point p = {t, v};
    return p;
}

}  // namespace

int main()
{
    static const double ys[10] = {0, 10, 0, 50, 0, 0, 30, 0, 5, 0};
    std::vector<Point> src;
    for (int i = 0; i < 10; ++i) {
        src.push_back(P(i, ys[i]));
    }

    std::vector<Point> out;
    Lttb::Downsample(src.begin(), src.size(), std::back_inserter(out), 4);
    std::vector<Point> want4;
    want4.push_back(P(0, 0));
    want4.push_back(P(3, 50));
    want4.push_back(P(5, 0));
    want4.push_back(P(9, 0));
    expect(out, want4, "10 points to 4");

    out.clear();
    Lttb::Downsample(src.begin(), src.size(), std::back_inserter(out), 3);
    std::vector<Point> want3;
    want3.push_back(P(0, 0));
    want3.push_back(P(3, 50));
    want3.push_back(P(9, 0));
    expect(out, want3, "10 points to 3");

    out.clear();
    Lttb::Downsample(src.begin(), src.size(), std::back_inserter(out), 2);
    std::vector<Point> want2(1, P(0, 0));
    want2.push_back(P(9, 0));
    expect(out, want2, "10 points to 2");

    out.clear();
    Lttb::Downsample(src.begin(), src.size(), std::back_inserter(out), 1);
    expect(out, std::vector<Point>(1, P(0, 0)), "10 points to 1");

    out.clear();
    Lttb::Downsample(src.begin(), src.size(), std::back_inserter(out), 0);
    expect(out, std::vector<Point>(), "destination size 0");

    out.clear();
    Lttb::Downsample(src.begin(), 0, std::back_inserter(out), 4);
    expect(out, std::vector<Point>(), "source size 0");

    out.clear();
    Lttb::Downsample(src.begin(), src.size(), std::back_inserter(out), 20);
    expect(out, src, "destination larger than source copies everything");

    // Bucket means decide the picks here, so a wrong x or y mean changes the result.
    static const double zs[10] = {0, 7, 4, 8, 3, 3, 7, 8, 8, 7};
    std::vector<Point> src2;
    for (int i = 0; i < 10; ++i) {
        src2.push_back(P(i, zs[i]));
    }
    out.clear();
    Lttb::Downsample(src2.begin(), src2.size(), std::back_inserter(out), 4);
    std::vector<Point> want4b;
    want4b.push_back(P(0, 0));
    want4b.push_back(P(1, 7));
    want4b.push_back(P(5, 3));
    want4b.push_back(P(9, 7));
    expect(out, want4b, "bucket means, 10 points to 4");

    Point arr[4];
    Lttb::Downsample(&src[0], src.size(), arr, 4);
    std::vector<Point> viaArray(arr, arr + 4);
    expect(viaArray, want4, "raw pointers");

    if (failures == 0) {
        std::puts("ok");
    }
    return failures == 0 ? 0 : 1;
}
