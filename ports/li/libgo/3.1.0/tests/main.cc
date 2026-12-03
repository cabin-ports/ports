#include <libgo/libgo.h>

#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

// Runs a one-thread scheduler until one of its coroutines stops it.
static void run_one_thread(co::Scheduler* s) {
  std::thread t([s] { s->Start(1, 1); });
  t.join();
}

int main() {
  {
    // co_yield moves the coroutine behind the other runnable one.
    co::Scheduler* s = co::Scheduler::Create();
    std::vector<int> order;
    go co_scheduler(s)[&] {
      order.push_back(1);
      co_yield;
      order.push_back(2);
    };
    go co_scheduler(s)[&] {
      order.push_back(3);
      co_yield;
      order.push_back(4);
      s->Stop();
    };
    run_one_thread(s);
    check(order == std::vector<int>{1, 3, 2, 4}, "co_yield order");
  }

  {
    // The hooked sleep suspends only its coroutine, so the scheduler thread
    // runs the other one meanwhile.
    co::Scheduler* s = co::Scheduler::Create();
    std::vector<char> order;
    go co_scheduler(s)[&] {
      order.push_back('a');
      co_sleep(50);
      order.push_back('c');
      s->Stop();
    };
    go co_scheduler(s)[&] { order.push_back('b'); };
    run_one_thread(s);
    check(order == std::vector<char>{'a', 'b', 'c'}, "hooked sleep order");
  }

  {
    co::Scheduler* s = co::Scheduler::Create();

    // 100 coroutines hand 0..99 through an unbuffered channel to this
    // (non-coroutine) thread.
    co_chan<int> ch;
    for (int i = 0; i < 100; ++i) {
      go co_scheduler(s)[ch, i] { ch << i; };
    }
    std::thread t([s] { s->Start(2); });

    std::vector<int> seen(100, 0);
    int received = 0;
    long sum = 0;
    for (int i = 0; i < 100; ++i) {
      int v = -1;
      if (!ch.TimedPop(v, std::chrono::seconds(10))) break;
      ++received;
      sum += v;
      if (v >= 0 && v < 100) ++seen[v];
    }
    check(received == 100, "channel received 100 values");
    check(sum == 4950, "channel value sum");
    check(seen == std::vector<int>(100, 1), "channel delivers each value once");

    // Four coroutines yield inside a co_mutex critical section; mutual
    // exclusion keeps every read-modify-write of the counter.
    co_mutex m;
    int counter = 0;
    co_chan<int> done(4);
    for (int w = 0; w < 4; ++w) {
      go co_scheduler(s)[&m, &counter, done] {
        for (int i = 0; i < 1000; ++i) {
          std::lock_guard<co_mutex> lock(m);
          int v = counter;
          co_yield;
          counter = v + 1;
        }
        done << 1;
      };
    }
    int finished = 0;
    for (int w = 0; w < 4; ++w) {
      int one = 0;
      if (!done.TimedPop(one, std::chrono::seconds(10))) break;
      finished += one;
    }
    check(finished == 4, "co_mutex workers finished");
    check(counter == 4000, "co_mutex counter");

    s->Stop();
    t.join();
  }

  if (failures != 0) return 1;
  std::puts("libgo ok");
  return 0;
}
