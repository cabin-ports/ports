#include <fameta/counter.hpp>

#include <cstdio>

template <int I>
struct U;

constexpr fameta::counter<U<1>, 100> C1;
constexpr int a1[] = {C1.next<__COUNTER__>(), C1.next<__COUNTER__>(), C1.next<__COUNTER__>()};
static_assert(a1[0] == 100 && a1[1] == 101 && a1[2] == 102, "start 100");

constexpr fameta::counter<U<2>, 100, 10> C2;
constexpr int a2[] = {C2.next<__COUNTER__>(), C2.next<__COUNTER__>(), C2.next<__COUNTER__>()};
static_assert(a2[0] == 100 && a2[1] == 110 && a2[2] == 120, "step 10");

constexpr fameta::counter<U<3>, 1000, -10> C3;
constexpr int a3[] = {C3.next<__COUNTER__>(), C3.next<__COUNTER__>(), C3.next<__COUNTER__>()};
static_assert(a3[0] == 1000 && a3[1] == 990 && a3[2] == 980, "step -10");

struct C4 : fameta::counter<C4> {};
constexpr int a4[] = {C4::next<__COUNTER__>(), C4::next<__COUNTER__>(), C4::next<__COUNTER__>()};
static_assert(a4[0] == 0 && a4[1] == 1 && a4[2] == 2, "CRTP");

constexpr int cur4 = C4::current<__COUNTER__>();
static_assert(cur4 == 2, "current() after three next()");

#define CHECK(x) do { if (!(x)) { std::printf("FAIL: %s\n", #x); return 1; } } while (0)

int main() {
  CHECK(a1[0] == 100 && a1[1] == 101 && a1[2] == 102);
  CHECK(a2[0] == 100 && a2[1] == 110 && a2[2] == 120);
  CHECK(a3[0] == 1000 && a3[1] == 990 && a3[2] == 980);
  CHECK(a4[0] == 0 && a4[1] == 1 && a4[2] == 2);
  CHECK(cur4 == 2);
  return 0;
}
