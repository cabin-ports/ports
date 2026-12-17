#include <atomic>

#include "hwy/contrib/thread_pool/thread_pool.h"

int main() {
  hwy::ThreadPool pool(hwy::ThreadPool::MaxThreads() ? 1 : 0);
  std::atomic<uint64_t> sum(0);
  pool.Run(1, 11, [&](uint64_t i, size_t) { sum.fetch_add(i); });
  return sum.load() == 55 ? 0 : 1;
}
