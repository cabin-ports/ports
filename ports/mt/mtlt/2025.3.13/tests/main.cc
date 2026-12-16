#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <stdexcept>
#include <vector>

#include <mtlt/adapters.h>
#include <mtlt/matrix.h>
#include <mtlt/matrix_type_traits.h>
#include <mtlt/print.h>
#include <mtlt/static_matrix.h>

static int failures = 0;

#define CHECK(cond)                                                  \
  do {                                                               \
    if (!(cond)) {                                                   \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__,    \
                   __LINE__, #cond);                                 \
      ++failures;                                                    \
    }                                                                \
  } while (0)

int main() {
  mtlt::matrix<int> m(2, 2, {1, 2, 3, 4});
  CHECK(m.rows() == 2);
  CHECK(m.cols() == 2);
  CHECK(m(1, 0) == 3);
  CHECK(m.sum() == 10);
  CHECK(m.trace() == 5);
  CHECK(m.transpose()(0, 1) == 3);
  CHECK(m.determinant_laplacian() == -2.0);
  CHECK(std::abs(m.determinant_gaussian() + 2.0) < 1e-9);

  mtlt::matrix<int> d(3, 3, {2, 1, 1, 1, 3, 2, 1, 1, 4});
  CHECK(d.determinant_laplacian() == 16.0);
  CHECK(std::abs(d.determinant_gaussian() - 16.0) < 1e-9);

  mtlt::matrix<int> q(2, 2, {1, 2, 3, 4});
  q.mul_by_element(m);
  CHECK(q(0, 0) == 1);
  CHECK(q(0, 1) == 4);
  CHECK(q(1, 0) == 9);
  CHECK(q(1, 1) == 16);

  mtlt::matrix<int> p(2, 2, {1, 2, 3, 4});
  p.mul(m);
  CHECK(p(0, 0) == 7);
  CHECK(p(0, 1) == 10);
  CHECK(p(1, 0) == 15);
  CHECK(p(1, 1) == 22);

  mtlt::static_matrix<int, 2, 3> s(std::array<int, 6>{1, 2, 3, 4, 5, 6});
  CHECK(s.rows() == 2);
  CHECK(s(0, 2) == 3);
  CHECK(s(1, 0) == 4);
  CHECK(s(1, 2) == 6);

  bool threw = false;
  try {
    mtlt::matrix<int>(2, 3).trace();
  } catch (const std::logic_error &) {
    threw = true;
  }
  CHECK(threw);

  std::vector<int> v{1, 2, 3};
  std::vector<int> reversed;
  for (int x : mtlt::reverse(v)) reversed.push_back(x);
  CHECK((reversed == std::vector<int>{3, 2, 1}));

  CHECK(mtlt::is_atomic<std::atomic<int>>::value);
  CHECK(!mtlt::is_atomic<int>::value);

  std::ostringstream os;
  std::ostream &o = os;
  mtlt::print(o, 42);
  CHECK(os.str() == "42\n");

  return failures == 0 ? 0 : 1;
}
