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

// Upstream's stop() can miss a worker that is about to wait, and add_task()
// wakes one worker only.  Keep adding tasks, which notify under the task mutex
// such a worker holds until it waits, until stop() returns.
void stop_pool(tacopie::utils::thread_pool& pool) {
  std::atomic<bool> stopped(false);
  std::thread stopper([&] {
    pool.stop();
    stopped = true;
  });
  while (!stopped) {
    pool.add_task([] {});
    std::this_thread::yield();
  }
  stopper.join();
}

}  // namespace

int main() {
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

    stop_pool(pool);
    CHECK(!pool.is_running());
  }

  // set_nb_threads() grows the pool: three tasks that wait for each other
  // finish only if three workers run at once.
  {
    tacopie::utils::thread_pool pool(1);
    pool.set_nb_threads(3);
    std::mutex m;
    std::condition_variable cv;
    int arrived = 0;
    int met = 0;
    for (int i = 0; i < 3; ++i) {
      pool.add_task([&] {
        std::unique_lock<std::mutex> lock(m);
        ++arrived;
        cv.notify_all();
        if (cv.wait_for(lock, std::chrono::seconds(10), [&] { return arrived == 3; })) {
          ++met;
          cv.notify_all();
        }
      });
    }
    {
      std::unique_lock<std::mutex> lock(m);
      CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return met == 3; }));
    }
    stop_pool(pool);
  }

  // set_nb_threads() shrinks it: surplus workers retire before taking a task,
  // so with one worker left a second task waits for the first.
  {
    tacopie::utils::thread_pool pool(3);
    pool.set_nb_threads(1);
    std::mutex m;
    std::condition_variable cv;
    bool started = false, release = false, second_ran = false;
    pool.add_task([&] {
      std::unique_lock<std::mutex> lock(m);
      started = true;
      cv.notify_all();
      cv.wait_for(lock, std::chrono::seconds(10), [&] { return release; });
    });
    pool.add_task([&] {
      std::lock_guard<std::mutex> lock(m);
      second_ran = true;
      cv.notify_all();
    });
    std::unique_lock<std::mutex> lock(m);
    CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return started; }));
    CHECK(!cv.wait_for(lock, std::chrono::milliseconds(300), [&] { return second_ran; }));
    release = true;
    cv.notify_all();
    CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return second_ran; }));
    lock.unlock();
    stop_pool(pool);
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
    auto service = std::make_shared<tacopie::io_service>();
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

    tacopie::io_service service;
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

    // set_nb_workers(2) lets two callbacks run at once: each waits for the
    // other, which a single worker could never satisfy.
    int fds2[2];
    CHECK(pipe(fds2) == 0);
    tacopie::tcp_socket socket2(fds2[0], "pipe2", 8, tacopie::tcp_socket::type::CLIENT);
    service.set_nb_workers(2);
    int arrived = 0, met = 0;
    auto rendezvous = [&](tacopie::fd_t fd) {
      char c = 0;
      if (read(fd, &c, 1) != 1) {
        return;
      }
      std::unique_lock<std::mutex> lock(m);
      ++arrived;
      cv.notify_all();
      if (cv.wait_for(lock, std::chrono::seconds(10), [&] { return arrived == 2; })) {
        ++met;
        cv.notify_all();
      }
    };
    service.track(socket, rendezvous);
    service.track(socket2, rendezvous);
    CHECK(write(fds[1], "y", 1) == 1);
    CHECK(write(fds2[1], "z", 1) == 1);
    {
      std::unique_lock<std::mutex> lock(m);
      CHECK(cv.wait_for(lock, std::chrono::seconds(10), [&] { return met == 2; }));
    }
    service.untrack(socket);
    service.untrack(socket2);
    service.wait_for_removal(socket);
    service.wait_for_removal(socket2);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    close(fds[0]);
    close(fds[1]);
    close(fds2[0]);
    close(fds2[1]);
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
