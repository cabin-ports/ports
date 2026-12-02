#include <thread_pool/thread_pool.h>
#include <thread_pool/version.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>

static int multiply(int a, int b) { return a * b; }

static int failures = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

int main() {
  CHECK(std::string(THREADPOOL_VERSION) == "0.7.0");
  CHECK(THREADPOOL_VERSION_MAJOR == 0 && THREADPOOL_VERSION_MINOR == 7 &&
        THREADPOOL_VERSION_PATCH == 0);

  {
    dp::thread_pool pool(4);
    CHECK(pool.size() == 4);
    CHECK(pool.enqueue(multiply, 3, 4).get() == 12);
    CHECK(pool.enqueue([](int a, int b) { return a - b; }, 10, 3).get() == 7);
    CHECK(pool.enqueue(std::multiplies<int>{}, 3, 4).get() == 12);

    int value = 8;
    pool.enqueue([](int &x) { x *= 2; }, std::ref(value)).wait();
    CHECK(value == 16);

    std::atomic<int> done{0};
    for (int i = 0; i < 8; ++i) {
      pool.enqueue_detach([&done] { ++done; });
    }
    pool.wait_for_tasks();
    CHECK(done.load() == 8);
  }

  std::atomic<int> counter{0};
  constexpr int total_tasks = 30;
  {
    dp::thread_pool pool(4);
    for (int i = 0; i < total_tasks; ++i) {
      pool.enqueue_detach([i, &counter] {
        std::this_thread::sleep_for(std::chrono::milliseconds(i + 1));
        ++counter;
      });
    }
  }
  CHECK(counter.load() == total_tasks);

  return failures == 0 ? 0 : 1;
}
