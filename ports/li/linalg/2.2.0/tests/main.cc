#include <linalg.h>

#include <cstdio>
#include <sstream>
#include <unordered_set>

using namespace linalg::aliases;
using namespace linalg::ostream_overloads;

namespace
{
int failures = 0;

void check(bool ok, const char *what)
{
    if (!ok)
    {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

static_assert(dot(int3{1, 2, 3}, int3{4, 5, 6}) == 32, "constexpr dot");
} // namespace

int main()
{
    const float3 a{1, 2, 3}, b{4, 5, 6};
    check(dot(a, b) == 32, "dot");
    check(cross(a, b) == float3(-3, 6, -3), "cross");
    check(length(float3{3, 4, 0}) == 5, "length");
    check(normalize(float3{0, 0, 2}) == float3(0, 0, 1), "normalize");

    const float2x2 m{{1, 2}, {3, 4}};
    check(determinant(m) == -2, "determinant");
    check(mul(m, float2{1, 2}) == float2(7, 10), "mul matrix by vector");
    const float2x2 id = mul(inverse(m), m);
    check(length(id.x - float2(1, 0)) < 1e-6f && length(id.y - float2(0, 1)) < 1e-6f, "inverse");

    const float4 q{1, 2, 3, 4};
    check(qmul(float4{0, 0, 0, 1}, q) == q, "qmul identity");
    check(qmul(float4{1, 0, 0, 0}, float4{0, 1, 0, 0}) == float4(0, 0, 1, 0), "qmul i*j=k");
    check(qmul(float4{1, 0, 0, 0}, float4{1, 0, 0, 0}) == float4(0, 0, 0, -1), "qmul i*i=-1");

    std::unordered_set<int3> set;
    set.insert(int3{1, 2, 3});
    set.insert(int3{3, 2, 1});
    set.insert(int3{1, 2, 3});
    check(set.size() == 2, "unordered_set");
    check(std::hash<int3>()(int3{1, 2, 3}) != std::hash<int3>()(int3{3, 2, 1}), "std::hash");

    std::ostringstream os;
    os << float2{1, 2};
    check(os.str() == "{1,2}", "ostream");

    return failures == 0 ? 0 : 1;
}
