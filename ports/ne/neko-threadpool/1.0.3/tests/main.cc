#include <neko/thread/threadPool.hpp>

#include <chrono>
#include <cstdlib>
#include <future>
#include <thread>
#include <utility>

int main() {
  using namespace std::chrono_literals;
  neko::thread::ThreadPool pool(1);
  auto result = pool.submit([](int a, int b) {
    return std::pair{std::this_thread::get_id(), a * b};
  }, 6, 7);
  struct TaskError {};
  auto failed = pool.submit([] { throw TaskError{}; });

  // The pool destructor waits without a timeout.
  if (!pool.waitForGlobalTasks(10s))
    std::_Exit(1);
  if (result.wait_for(0s) != std::future_status::ready ||
      failed.wait_for(0s) != std::future_status::ready)
    return 2;

  const auto [worker, value] = result.get();
  if (worker == std::this_thread::get_id() || value != 42)
    return 3;
  try {
    failed.get();
  } catch (const TaskError&) {
    return 0;
  }
  return 4;
}
