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
    CWaitForExit w;
    CHECK(w.CallbackWaitForExit(on_exit));
    // The destructor's close message is lost, and its join then hangs, if it
    // precedes the window, so a missing window exits without unwinding.
    HWND h = nullptr;
    for (int i = 0; i < 500 && !h; ++i) {
      HWND f = nullptr;
      while (!h && (f = FindWindowExA(HWND_MESSAGE, f, "drekar_message_window",
                                      nullptr)) != nullptr) {
        DWORD pid = 0;
        GetWindowThreadProcessId(f, &pid);
        if (pid == GetCurrentProcessId()) h = f;
      }
      if (!h) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (!h) {
      std::puts("message window not created");
      std::fflush(stdout);
      std::_Exit(1);
    }
    CHECK(calls == 0);
    // Close the window directly: the destructor's own read of the window
    // handle is not synchronized with the worker thread.
    if (!PostMessageA(h, WM_CLOSE, 0, 0)) std::_Exit(1);
    for (int i = 0; i < 500 && calls == 0; ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (calls == 0) {
      std::puts("callback not called after WM_CLOSE");
      std::fflush(stdout);
      std::_Exit(1);
    }
  }  // the destructor joins the finished thread
  CHECK(calls == 1);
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
