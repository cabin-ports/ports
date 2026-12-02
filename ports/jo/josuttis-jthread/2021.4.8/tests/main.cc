#include <condition_variable_any2.hpp>
#include <jthread.hpp>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <thread>

static int failures = 0;

#define CHECK(c)                                          \
  do {                                                    \
    if (!(c)) {                                           \
      std::printf("%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #c); \
      ++failures;                                         \
    }                                                     \
  } while (0)

int main() {
  CHECK(!std::stop_token{}.stop_possible());

  {
    std::stop_source src;
    int hits = 0;
    {
      std::stop_callback cb(src.get_token(), [&] { ++hits; });
      CHECK(src.request_stop());
      CHECK(hits == 1);
      CHECK(!src.request_stop());
      CHECK(src.stop_requested());
    }
    CHECK(hits == 1);
  }

  // Tokens that outlive their source with no stop requested (upstream issue
  // #42's double delete at master's head).
  {
    std::stop_token t1, t2;
    {
      std::stop_source s;
      t1 = s.get_token();
      t2 = t1;
      CHECK(t1.stop_possible() && t2.stop_possible());
    }
    CHECK(!t1.stop_possible());
    CHECK(!t2.stop_possible());
  }

  {
    std::atomic<int> n{0};
    std::stop_token tok;
    {
      std::jthread t([&](std::stop_token st) {
        while (!st.stop_requested()) {
          ++n;
          std::this_thread::yield();
        }
      });
      while (n.load() == 0) std::this_thread::yield();
      tok = t.get_stop_token();
      CHECK(!tok.stop_requested());
    }
    CHECK(tok.stop_requested());
    CHECK(n.load() > 0);
  }

  {
    std::condition_variable_any2 cv;
    std::mutex m;
    std::stop_source src;
    std::atomic<bool> started{false};
    bool woke = false;
    std::jthread waiter([&] {
      std::unique_lock<std::mutex> lk(m);
      started = true;
      woke = !cv.wait(lk, src.get_token(), [] { return false; });
    });
    while (!started.load()) std::this_thread::yield();
    {
      std::lock_guard<std::mutex> lk(m);  // waiter is now inside wait
    }
    src.request_stop();
    waiter.join();
    CHECK(woke);
  }

  std::puts(failures ? "FAIL" : "OK");
  return failures != 0;
}
