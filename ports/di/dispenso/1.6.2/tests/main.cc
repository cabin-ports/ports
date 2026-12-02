#include <dispenso/concurrent_vector.h>
#include <dispenso/future.h>
#include <dispenso/parallel_for.h>
#include <dispenso/task_set.h>
#include <dispenso/thread_pool.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <future>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

int main() {
  dispenso::ThreadPool pool(4);
  check(pool.numThreads() == 4, "pool has 4 threads");

  // A TaskSet on the pool: 1 + 2 + ... + 100.
  {
    std::atomic<int> sum{0};
    dispenso::TaskSet tasks(pool);
    for (int i = 1; i <= 100; ++i) {
      tasks.schedule([&sum, i] { sum.fetch_add(i, std::memory_order_relaxed); });
    }
    tasks.wait();
    check(sum.load() == 5050, "task set sums 1..100 to 5050");
  }

  // parallel_for on the global pool: squares of 0..999.
  {
    std::vector<std::size_t> v(1000);
    dispenso::parallel_for(std::size_t(0), std::size_t(1000),
                           [&v](std::size_t i) { v[i] = i * i; });
    check(v[999] == 998001, "parallel_for wrote 999 * 999");
    std::size_t total = 0;
    for (std::size_t x : v) {
      total += x;
    }
    check(total == 332833500, "parallel_for squares sum to 332833500");
  }

  // async forced onto the pool's queue.
  {
    dispenso::Future<int> f = dispenso::async(
        pool, std::launch::async, [](int a, int b) { return a * b; }, 6, 7);
    check(f.get() == 42, "async future holds 6 * 7");
  }

  // A ConcurrentVector grown from several tasks at once.
  {
    dispenso::ConcurrentVector<int> cv;
    dispenso::TaskSet tasks(pool);
    for (int t = 0; t < 8; ++t) {
      tasks.schedule([&cv, t] {
        for (int j = 0; j < 100; ++j) {
          cv.push_back(t * 100 + j);
        }
      });
    }
    tasks.wait();
    check(cv.size() == 800, "concurrent vector holds 800 elements");
    std::vector<int> sorted(cv.begin(), cv.end());
    std::sort(sorted.begin(), sorted.end());
    bool each = sorted.size() == 800;
    for (std::size_t i = 0; each && i < sorted.size(); ++i) {
      each = sorted[i] == static_cast<int>(i);
    }
    check(each, "concurrent vector holds each of 0..799 once");
  }

  if (failures == 0) {
    std::puts("dispenso: all checks passed");
  }
  return failures == 0 ? 0 : 1;
}
