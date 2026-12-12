// Exercises mpark::patterns as a C++17 consumer: expression, wildcard, arg, identifier (repeated),
// destructure, variadic, optional, as, visit and alternation patterns, guards, if_let and for_let,
// checking which arm runs and what it binds.
#include <mpark/patterns.hpp>

#include <any>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char *what, int line) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(x) check((x), #x, __LINE__)

using namespace mpark::patterns;

int factorial(int n) {
  return match(n)(pattern(0) = [] { return 1; },
                  pattern(_) = [n] { return n * factorial(n - 1); });
}

int fizz(int i) {
  return match(i % 3, i % 5)(pattern(0, 0) = [] { return 3; },
                             pattern(0, _) = [] { return 1; },
                             pattern(_, 0) = [] { return 2; },
                             pattern(_, _) = [] { return 0; });
}

std::string same(int lhs, int rhs) {
  IDENTIFIERS(x, y);
  return match(lhs, rhs)(pattern(x, x) = [](auto) { return std::string("same"); },
                         pattern(x, y) = [](auto a, auto b) {
                           return "diff" + std::to_string(a) + std::to_string(b);
                         });
}

struct Shape { virtual ~Shape() = default; };
struct Circle : Shape {};
struct Square : Shape {};

std::string shape_name(const std::unique_ptr<Shape> &s) {
  return match(s)(pattern(some(as<Circle>(_))) = [] { return std::string("circle"); },
                  pattern(some(as<Square>(_))) = [] { return std::string("square"); },
                  pattern(_) = [] { return std::string("other"); });
}

struct Visitor {
  std::string operator()(int n) const { return "int" + std::to_string(n); }
  std::string operator()(const std::string &s) const { return "str" + s; }
};

struct Agg { int a; int b; };

}  // namespace

int main() {
  // Expression, wildcard.
  CHECK(factorial(5) == 120);
  CHECK(fizz(15) == 3 && fizz(9) == 1 && fizz(10) == 2 && fizz(7) == 0);

  // Arg binds the value.
  CHECK(match(7)(pattern(arg) = [](int n) { return n + 1; }) == 8);

  // Identifiers: repeated ones must compare equal; guards.
  CHECK(same(101, 101) == "same");
  CHECK(same(101, 202) == "diff101202");
  {
    IDENTIFIERS(_x, _y);
    int r = match(101, 202)(pattern(_x, _x) = [] { return 0; },
                            pattern(_x, _y).when(_x > _y) = [] { return 1; },
                            pattern(_x, _y).when(_x < _y) = [] { return 2; });
    CHECK(r == 2);
  }

  // Destructure: tuple, array, aggregate.
  {
    IDENTIFIERS(x, y);
    auto t = std::make_tuple(1, std::string("a"), 2.5);
    CHECK(match(t)(pattern(ds(arg, arg, arg)) = [](int a, const std::string &b, double c) {
      return a == 1 && b == "a" && c == 2.5;
    }));
    std::tuple<int, int> t2{4, 4};
    std::optional<int> o = 4;
    CHECK(match(t2, o)(pattern(ds(x, x), some(x)) = [](auto v) { return v; },
                       pattern(_, _) = [] { return -1; }) == 4);
    std::tuple<int, int> t3{4, 5};
    CHECK(match(t3, o)(pattern(ds(x, y), some(x)) = [](auto a, auto b) { return a * 10 + b; },
                       pattern(_, _) = [] { return -1; }) == 45);
    int arr[2] = {7, 8};
    CHECK(match(arr)(pattern(ds(7, arg)) = [](int v) { return v; },
                     pattern(_) = [] { return -1; }) == 8);
    Agg agg{3, 9};
    CHECK(match(agg)(pattern(ds(3, arg)) = [](int v) { return v; },
                     pattern(_) = [] { return -1; }) == 9);
    CHECK(match(agg)(pattern(ds(4, arg)) = [](int v) { return v; },
                     pattern(_) = [] { return -1; }) == -1);
  }

  // Variadic.
  {
    auto t = std::make_tuple(101, 2, 3);
    CHECK(match(t)(pattern(ds(variadic(arg))) = [](const auto &...xs) { return (xs + ...); }) == 106);
    CHECK(match(5, t)(pattern(arg, ds(variadic(arg))) = [](const auto &...xs) { return (xs + ...); }) == 111);
  }

  // Optional: some, none, raw pointer.
  {
    std::optional<int> some_v = 42, none_v;
    CHECK(match(some_v)(pattern(some(arg)) = [](int x) { return x; },
                        pattern(none) = [] { return -1; }) == 42);
    CHECK(match(none_v)(pattern(some(arg)) = [](int x) { return x; },
                        pattern(none) = [] { return -1; }) == -1);
    int *p = nullptr;
    CHECK(match(p)(pattern(some(_)) = [] { return 1; }, pattern(none) = [] { return 0; }) == 0);
  }

  // As: polymorphic, variant, any.
  {
    CHECK(shape_name(std::make_unique<Square>()) == "square");
    CHECK(shape_name(std::make_unique<Circle>()) == "circle");
    CHECK(shape_name(std::unique_ptr<Shape>()) == "other");
    std::variant<int, std::string> v = 42;
    CHECK(match(v)(pattern(as<int>(arg)) = [](int n) { return n; },
                   pattern(as<std::string>(_)) = [] { return -1; }) == 42);
    std::any a = std::string("hi");
    CHECK(match(a)(pattern(as<int>(_)) = [] { return 1; },
                   pattern(as<std::string>(_)) = [] { return 2; }) == 2);
  }

  // Visit.
  {
    std::variant<int, std::string> v = std::string("x");
    CHECK(match(v)(pattern(vis(arg)) = Visitor{}) == "strx");
    v = 3;
    CHECK(match(v)(pattern(vis(arg)) = Visitor{}) == "int3");
  }

  // Alternation.
  {
    auto size = [](const std::string &str) {
      return match(str)(pattern(anyof("big", "large", "huge")) = [] { return 1; },
                        pattern(anyof("little", "small")) = [] { return 2; },
                        pattern(_) = [] { return 0; });
    };
    CHECK(size("large") == 1 && size("small") == 2 && size("medium") == 0);
  }

  // if_let and for_let, with Break and Continue.
  {
    std::optional<int> o = 42;
    int got = 0;
    if_let(pattern(some(arg)) = o) = [&](int x) { got = x; };
    CHECK(got == 42);
    o.reset();
    got = 0;
    if_let(pattern(some(arg)) = o) = [&](int x) { got = x; };
    CHECK(got == 0);

    std::vector<std::pair<int, int>> pairs = {{0, 1}, {1, 1}, {0, 0}, {0, 2}};
    std::vector<int> seen;
    for_let(pattern(ds(0, arg)) = pairs) = [&](int x) { seen.push_back(x); };
    CHECK((seen == std::vector<int>{1, 0, 2}));
    seen.clear();
    for_let(pattern(ds(0, arg)) = pairs) = [&](int x) {
      if (x == 0) return Break;
      seen.push_back(x);
      return Continue;
    };
    CHECK((seen == std::vector<int>{1}));
  }

  // No arm matches.
  {
    bool threw = false;
    try {
      match(3)(pattern(0) = [] {});
    } catch (const match_error &) {
      threw = true;
    }
    CHECK(threw);
  }

  return failures == 0 ? 0 : 1;
}
