#include <drekar_launch_process_cpp/drekar_launch_process_cpp.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#endif

static std::atomic<int> calls{0};
static void on_exit() { ++calls; }
static std::atomic<int> other_calls{0};
static void on_exit_other() { ++other_calls; }

#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      std::printf("%s:%d: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                           \
    }                                                     \
  } while (0)

int main() {
  using drekar_launch_process_cpp::CWaitForExit;
#ifdef _WIN32
  {
    std::thread([] {
      std::this_thread::sleep_for(std::chrono::seconds(5));
      std::puts("MEASURE: destructor still blocked after 5 s");
      std::fflush(stdout);
      std::_Exit(3);
    }).detach();
    {
      CWaitForExit w;
      w.CallbackWaitForExit(on_exit);
    }
    std::puts("MEASURE: destructor returned");
    std::fflush(stdout);
    return 4;
  }
#else
  {
    CWaitForExit w;
    CHECK(w.CallbackWaitForExit(on_exit));
    CHECK(calls == 0);
    std::raise(SIGINT);
    CHECK(calls == 1);
    std::raise(SIGTERM);
    CHECK(calls == 2);
    // A later registration replaces the callback.
    CHECK(w.CallbackWaitForExit(on_exit_other));
    std::raise(SIGTERM);
    CHECK(calls == 2 && other_calls == 1);
  }
  // A second object may be created once the first is destroyed.
  {
    CWaitForExit w;
    CHECK(w.CallbackWaitForExit(on_exit));
    std::raise(SIGINT);
    CHECK(calls == 3);
  }
#endif
  std::puts("ok");
  return 0;
}
