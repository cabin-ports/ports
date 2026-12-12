// No TCP connection is made, so the test needs no network (on Windows the
// io_service self-pipe is a loopback UDP socket): the thread pool, the
// error type and the default state of the TCP classes run everywhere, and on
// Unix an io_service polls a pipe wrapped as a tcp_socket and fires its read
// callback.
#include <tacopie/tacopie>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#else
#include <unistd.h>
#endif

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

}  // namespace

int shipped_main() {
#ifdef _WIN32
  WSADATA data;
  CHECK(WSAStartup(MAKEWORD(2, 2), &data) == 0);
#endif

  // thread_pool runs every task, grows, and stops.
  {
    tacopie::utils::thread_pool pool(2);
    pool.set_nb_threads(4);
    CHECK(pool.is_running());

    std::atomic<int> sum(0);
    std::mutex m;
    std::condition_variable cv;
    int finished = 0;
    for (int i = 1; i <= 10; ++i) {
      pool << [&, i] {
        sum += i;
        std::lock_guard<std::mutex> lock(m);
        ++finished;
        cv.notify_one();
      };
    }
    {
      std::unique_lock<std::mutex> lock(m);
      CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return finished == 10; }));
    }
    CHECK(sum == 55);

    pool.add_task([] { throw std::runtime_error("swallowed by the pool"); });
    pool.add_task([&] {
      std::lock_guard<std::mutex> lock(m);
      finished = 11;
      cv.notify_one();
    });
    {
      std::unique_lock<std::mutex> lock(m);
      CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return finished == 11; }));
    }

    // Upstream's stop() can miss a worker that is about to wait.  Once it has
    // begun, add_task() notifies under the task mutex, which such a worker
    // holds until it waits, so the wake-up cannot be lost.
    std::thread stopper([&] { pool.stop(); });
    while (pool.is_running()) {
      std::this_thread::yield();
    }
    pool.add_task([] {});
    stopper.join();
    CHECK(!pool.is_running());
  }

  // tacopie_error keeps its message, file and line.
  {
    bool caught = false;
    try {
      throw tacopie::tacopie_error("boom", "file.cc", 42);
    } catch (const tacopie::tacopie_error& e) {
      caught = std::string(e.what()) == "boom" && e.get_file() == "file.cc" &&
               e.get_line() == 42;
    }
    CHECK(caught);
  }

  // Objects start out idle and unconnected.
  {
    tacopie::tcp_socket socket;
    CHECK(socket.get_fd() == __TACOPIE_INVALID_FD);
    CHECK(socket.get_type() == tacopie::tcp_socket::type::UNKNOWN);

    tacopie::tcp_client client;
    CHECK(!client.is_connected());
    tacopie::tcp_server server;
    CHECK(!server.is_running());
  }

  // io_service construction starts and stops its poll thread (on Windows,
  // its self-pipe needs the WSAStartup above).  Its destructor stops the
  // private callback pool with thread_pool::stop(), so here and below its
  // workers only get time to begin waiting first, which makes a missed
  // wake-up unlikely rather than impossible.
  {
    auto service = std::make_shared<tacopie::io_service>(1);
    service->set_nb_workers(2);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

#ifndef _WIN32
  {
    int fds[2];
    CHECK(pipe(fds) == 0);
    tacopie::tcp_socket socket(fds[0], "pipe", 7, tacopie::tcp_socket::type::CLIENT);
    CHECK(socket.get_host() == "pipe");
    CHECK(socket.get_port() == 7);
    CHECK(socket.get_type() == tacopie::tcp_socket::type::CLIENT);
    CHECK(socket.get_fd() == fds[0]);

    tacopie::io_service service(1);
    std::mutex m;
    std::condition_variable cv;
    int fired_fd = -1;
    char received = 0;
    service.track(socket, [&](tacopie::fd_t fd) {
      char c = 0;
      ssize_t n = read(fd, &c, 1);
      std::lock_guard<std::mutex> lock(m);
      if (n == 1) {
        fired_fd = fd;
        received = c;
        cv.notify_one();
      }
    });

    CHECK(write(fds[1], "x", 1) == 1);
    {
      std::unique_lock<std::mutex> lock(m);
      CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return fired_fd != -1; }));
      CHECK(fired_fd == fds[0]);
      CHECK(received == 'x');
    }

    service.untrack(socket);
    service.wait_for_removal(socket);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    close(fds[0]);
    close(fds[1]);
  }
#endif

#ifdef _WIN32
  // tcp_client and tcp_server created the default io_service, whose self-pipe
  // is a socket: destroy it while Winsock is still up.
  tacopie::set_default_io_service(nullptr);
  WSACleanup();
#endif
  return failures == 0 ? 0 : 1;
}

// PROBE (never merged): the shipped test above, looped under a watchdog; then
// one reproduction, chosen by the build's standard.
#include <cstdlib>
#if defined(_MSVC_LANG)
#define PROBE_STD _MSVC_LANG
#else
#define PROBE_STD __cplusplus
#endif

namespace {
std::atomic<int> probe_phase(0), probe_iter(0), probe_tick(0);

template <class F>
void probe_run(int p, int n, F f) {
  probe_phase = p;
  std::printf("PROBE phase %d start\n", p);
  std::fflush(stdout);
  auto start = std::chrono::steady_clock::now();
  for (int i = 0; i < n; ++i) {
    probe_iter = i;
    f();
    ++probe_tick;
  }
  std::printf("PROBE phase %d ok: %d iterations in %lld ms\n", p, n,
              static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                         std::chrono::steady_clock::now() - start)
                                         .count()));
  std::fflush(stdout);
}
}  // namespace

int main() {
  std::thread([] {
    int last = -1, same = 0;
    for (;;) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      int t = probe_tick.load();
      if (t == last) {
        if (++same >= 15) {
          std::printf("PROBE HANG phase=%d iter=%d std=%ld\n", probe_phase.load(), probe_iter.load(),
                      static_cast<long>(PROBE_STD));
          std::fflush(stdout);
          std::_Exit(3);
        }
      } else {
        same = 0;
        last = t;
      }
    }
  }).detach();

  probe_run(1, 1000, [] {
    if (shipped_main() != 0) {
      std::printf("PROBE shipped test failed at iter %d\n", probe_iter.load());
      std::fflush(stdout);
      std::_Exit(4);
    }
#ifndef _WIN32
    tacopie::set_default_io_service(nullptr);
#endif
  });
#if PROBE_STD > 201402L
  // The old exit order: the default io_service outlives WSACleanup().
  probe_run(5, 500, [] {
#ifdef _WIN32
    WSADATA d;
    WSAStartup(MAKEWORD(2, 2), &d);
#endif
    { tacopie::tcp_client client; }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
#ifdef _WIN32
    WSACleanup();
#endif
    tacopie::set_default_io_service(nullptr);
  });
#else
  // The old pool teardown: stop() right after the last task.
  probe_run(3, 5000, [] {
    tacopie::utils::thread_pool pool(2);
    pool.set_nb_threads(4);
    std::mutex m;
    std::condition_variable cv;
    int finished = 0;
    for (int t = 0; t < 11; ++t) {
      pool << [&] {
        std::lock_guard<std::mutex> lock(m);
        ++finished;
        cv.notify_one();
      };
    }
    std::unique_lock<std::mutex> lock(m);
    cv.wait(lock, [&] { return finished == 11; });
    lock.unlock();
    pool.stop();
  });
#endif
  return 0;
}
