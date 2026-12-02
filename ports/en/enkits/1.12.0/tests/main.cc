#include <atomic>
#include <cstdint>
#include <cstdio>

#include "TaskScheduler.h"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__, #cond); \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

struct SumTask : enki::ITaskSet {
  std::atomic<uint64_t> sum{0};
  explicit SumTask(uint32_t n) : enki::ITaskSet(n, 1) {}
  void ExecuteRange(enki::TaskSetPartition range, uint32_t) override {
    uint64_t local = 0;
    for (uint32_t i = range.start; i < range.end; ++i) local += i;
    sum += local;
  }
};

struct OrderTask : enki::ITaskSet {
  std::atomic<int> *counter;
  int seen = -1;
  int add;
  OrderTask(std::atomic<int> *c, int a) : enki::ITaskSet(1), counter(c), add(a) {}
  void ExecuteRange(enki::TaskSetPartition, uint32_t) override {
    seen = counter->load();
    *counter += add;
  }
};

int main() {
  enki::TaskScheduler ts;
  ts.Initialize(4);
  CHECK(ts.GetNumTaskThreads() == 4);

  SumTask sum(1000);
  ts.AddTaskSetToPipe(&sum);
  ts.WaitforTask(&sum);
  CHECK(sum.GetIsComplete());
  CHECK(sum.sum.load() == 499500u);

  // The dependent task starts only once its dependency has finished.
  std::atomic<int> counter{0};
  OrderTask first(&counter, 10);
  OrderTask second(&counter, 5);
  enki::Dependency dep(&first, &second);
  ts.AddTaskSetToPipe(&first);
  ts.WaitforTask(&second);
  CHECK(first.GetIsComplete() && second.GetIsComplete());
  CHECK(first.seen == 0);
  CHECK(second.seen == 10);
  CHECK(counter.load() == 15);

  ts.WaitforAllAndShutdown();
  return failures ? 1 : 0;
}
