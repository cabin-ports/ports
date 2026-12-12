#include "marl/blockingcall.h"
#include "marl/defer.h"
#include "marl/event.h"
#include "marl/scheduler.h"
#include "marl/waitgroup.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>

static int failures = 0;

static void check(bool ok, int workers, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL (%d workers): %s\n", workers, what);
    failures++;
  }
}

// With 0 workers every task runs on this thread's fibers, switched whenever
// a task or this thread waits.
static void run(int workers) {
  marl::Scheduler::Config cfg;
  cfg.setWorkerThreadCount(workers);
  marl::Scheduler scheduler(cfg);
  scheduler.bind();
  defer(scheduler.unbind());

  check(marl::Scheduler::get() == &scheduler, workers, "Scheduler::get");
  check(scheduler.config().workerThread.count == workers, workers,
        "config().workerThread.count");

  const auto mainThread = std::this_thread::get_id();

  // 100 tasks and a WaitGroup.
  std::atomic<int> sum{0};
  std::atomic<int> onMain{0};
  marl::WaitGroup wg(100);
  for (int i = 1; i <= 100; i++) {
    marl::schedule([=, &sum, &onMain] {
      sum += i;
      if (std::this_thread::get_id() == mainThread) {
        onMain++;
      }
      wg.done();
    });
  }
  wg.wait();
  check(sum == 5050, workers, "sum of 1..100 from 100 tasks");
  check(onMain == (workers == 0 ? 100 : 0), workers,
        "tasks run on the bound thread only without workers");

  // Two tasks take turns through auto-reset Events.
  std::string order;
  marl::Event ping;
  marl::Event pong;
  marl::WaitGroup turns(2);
  marl::schedule([=, &order] {
    for (int i = 0; i < 3; i++) {
      ping.wait();
      order += 'A';
      pong.signal();
    }
    turns.done();
  });
  marl::schedule([=, &order] {
    for (int i = 0; i < 3; i++) {
      pong.wait();
      order += 'B';
      ping.signal();
    }
    turns.done();
  });
  ping.signal();
  turns.wait();
  check(order == "ABABAB", workers, "Event ping-pong order");

  // blocking_call runs a function that blocks the OS thread on a new thread,
  // so the calling task's fiber yields and another task can unblock it.
  std::mutex mutex;
  std::condition_variable cv;
  bool released = false;
  bool sawRelease = false;
  std::thread::id caller, callee;
  marl::Event entered;
  marl::WaitGroup blocking(2);
  marl::schedule([=, &mutex, &cv, &released, &sawRelease, &caller, &callee] {
    caller = std::this_thread::get_id();
    entered.signal();
    sawRelease = marl::blocking_call([&] {
      callee = std::this_thread::get_id();
      std::unique_lock<std::mutex> lock(mutex);
      return cv.wait_for(lock, std::chrono::seconds(20),
                         [&] { return released; });
    });
    blocking.done();
  });
  marl::schedule([=, &mutex, &cv, &released] {
    entered.wait();
    {
      std::lock_guard<std::mutex> lock(mutex);
      released = true;
    }
    cv.notify_all();
    blocking.done();
  });
  blocking.wait();
  check(sawRelease, workers, "blocking_call let another task run");
  check(callee != caller, workers, "blocking_call ran on another thread");
}

int main() {
  run(0);
  run(4);
  if (failures != 0) {
    return 1;
  }
  std::puts("marl: all checks passed");
  return 0;
}
