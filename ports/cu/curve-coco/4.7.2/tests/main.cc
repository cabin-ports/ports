#include <coco/generator/generator.hpp>
#include <coco/latch/latch.hpp>
#include <coco/promise/promise.hpp>
#include <coco/stray/stray.hpp>
#include <coco/task/task.hpp>
#include <coco/utils/utils.hpp>

#include <cstdio>
#include <thread>
#include <utility>
#include <vector>

static int failures = 0;

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                \
    }                                                            \
  } while (0)

static bool lazy_started = false;

coco::task<int> ten() { co_return 10; }

coco::task<int> lazy_twenty() {
  co_await coco::task<int>::make_lazy{};
  lazy_started = true;
  co_return 20;
}

coco::generator<int> count(int n) {
  for (int i = 0; i < n; ++i) co_yield i;
}

coco::stray wait_on(coco::latch& l, bool& done) {
  co_await l;
  done = true;
}

int main() {
  CHECK(coco::await(ten()) == 10);

  // A lazy task does not run until it is awaited.
  auto lazy = lazy_twenty();
  CHECK(!lazy_started);
  CHECK(coco::await(std::move(lazy)) == 20);
  CHECK(lazy_started);

  std::vector<int> seen;
  for (int v : count(5)) seen.push_back(v);
  CHECK((seen == std::vector<int>{0, 1, 2, 3, 4}));

  auto [a, b] = coco::await(coco::when_all(ten(), lazy_twenty()));
  CHECK(a == 10);
  CHECK(b == 20);

  coco::latch l{2};
  bool done = false;
  wait_on(l, done);
  CHECK(!done);
  l.count_down();
  CHECK(!done);
  l.count_down();
  CHECK(done);

  // The waiter is registered before the producer starts: upstream's future
  // can lose a wakeup that lands between await_ready and await_suspend.
  coco::promise<int> p;
  int received = 0;
  coco::then(p.get_future(), [&received](int v) { received = v; });
  CHECK(received == 0);
  std::thread t{[p = std::move(p)]() mutable { p.set_value(42); }};
  t.join();
  CHECK(received == 42);

  return failures == 0 ? 0 : 1;
}
