#include <kvasir/mpl/mpl.hpp>

#include <cstdio>
#include <type_traits>
#include <vector>

namespace mpl = kvasir::mpl;
using mpl::int_;
using mpl::list;

template <typename T, typename U>
using lt = mpl::bool_<(T::value < U::value)>;
template <typename T>
using less_than_5 = mpl::bool_<(T::value < 5)>;
template <typename T>
using is_even = mpl::bool_<(T::value % 2 == 0)>;
template <typename T>
using twice = int_<T::value * 2>;
template <typename A, typename B>
using add = int_<A::value + B::value>;

using input = list<int_<3>, int_<0>, int_<7>, int_<2>, int_<1>, int_<3>, int_<4>>;

// Each static_assert proves the exact resulting list at compile time.
static_assert(std::is_same<mpl::eager::sort<input, lt>,
                           list<int_<0>, int_<1>, int_<2>, int_<3>, int_<3>, int_<4>, int_<7>>>::value, "sort");
static_assert(mpl::eager::size<input>::value == 7, "size");
static_assert(std::is_same<mpl::eager::fold_left<input, int_<0>, add>, int_<20>>::value, "fold_left");
static_assert(std::is_same<mpl::eager::transform<input, twice>,
                           list<int_<6>, int_<0>, int_<14>, int_<4>, int_<2>, int_<6>, int_<8>>>::value, "transform");
static_assert(std::is_same<mpl::eager::filter<input, is_even>, list<int_<0>, int_<2>, int_<4>>>::value, "filter");
static_assert(std::is_same<mpl::eager::remove_if<input, less_than_5>, list<int_<7>>>::value, "remove_if");
static_assert(std::is_same<mpl::eager::reverse<input>,
                           list<int_<4>, int_<3>, int_<1>, int_<2>, int_<7>, int_<0>, int_<3>>>::value, "reverse");
static_assert(std::is_same<mpl::eager::find_if<input, is_even>,
                           list<int_<0>, int_<7>, int_<2>, int_<1>, int_<3>, int_<4>>>::value, "find_if");
static_assert(mpl::eager::count_if<input, less_than_5>::value == 6, "count_if");
static_assert(std::is_same<mpl::eager::zip_with<list, list<int_<1>, int_<2>>, list<int_<3>, int_<4>>>,
                           list<list<int_<1>, int_<3>>, list<int_<2>, int_<4>>>>::value, "zip_with");
static_assert(std::is_same<mpl::eager::join<list<int_<1>>, list<int_<2>, int_<3>>>,
                           list<int_<1>, int_<2>, int_<3>>>::value, "join");
static_assert(mpl::eager::at<input, 2>::value == 7, "at");

template <typename L>
struct values_of;
template <typename... Ts>
struct values_of<list<Ts...>> {
  static std::vector<long long> get() { return std::vector<long long>{Ts::value...}; }
};
template <typename L>
std::vector<long long> values() {
  return values_of<L>::get();
}

static bool check(const char* what, const std::vector<long long>& got, const std::vector<long long>& want) {
  if (got == want) return true;
  std::printf("%s mismatch\n", what);
  return false;
}

int main() {
  bool ok = true;
  ok &= check("sort", values<mpl::eager::sort<input, lt>>(), {0, 1, 2, 3, 3, 4, 7});
  ok &= check("transform", values<mpl::eager::transform<input, twice>>(), {6, 0, 14, 4, 2, 6, 8});
  ok &= check("filter", values<mpl::eager::filter<input, is_even>>(), {0, 2, 4});
  ok &= check("remove_if", values<mpl::eager::remove_if<input, less_than_5>>(), {7});
  ok &= check("reverse", values<mpl::eager::reverse<input>>(), {4, 3, 1, 2, 7, 0, 3});
  ok &= check("join", values<mpl::eager::join<list<int_<1>>, list<int_<2>, int_<3>>>>(), {1, 2, 3});
  ok &= mpl::eager::size<input>::value == 7;
  ok &= mpl::eager::fold_left<input, int_<0>, add>::value == 20;
  ok &= mpl::eager::count_if<input, less_than_5>::value == 6;
  return ok ? 0 : 1;
}
