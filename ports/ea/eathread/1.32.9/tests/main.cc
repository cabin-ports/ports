#include <eathread/eathread_atomic.h>
#include <eathread/eathread_mutex.h>
#include <eathread/eathread_semaphore.h>
#include <eathread/eathread_thread.h>
#include <eathread/version.h>

#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

EA::Thread::AtomicInt32 atomicCount(0);
EA::Thread::Mutex mutex;
int guardedCount = 0;

intptr_t work(void *) {
  for (int i = 0; i < 1000; ++i) {
    atomicCount.Increment();
    mutex.Lock();
    // A yield between the read and the write makes a lock that does not
    // exclude lose updates.
    const int seen = guardedCount;
    EA::Thread::ThreadSleep(EA::Thread::kTimeoutYield);
    guardedCount = seen + 1;
    mutex.Unlock();
  }
  return 7;
}

} // namespace

int main() {
  EA::Thread::Thread threads[4];
  for (EA::Thread::Thread &t : threads) {
    // WaitForEnd on a thread that never started would wait forever.
    if (t.Begin(work) == EA::Thread::kThreadIdInvalid) {
      std::printf("FAIL: Thread::Begin\n");
      return 1;
    }
  }
  for (EA::Thread::Thread &t : threads) {
    intptr_t rv = 0;
    check(t.WaitForEnd(EA::Thread::kTimeoutNone, &rv) == EA::Thread::Thread::kStatusEnded,
          "WaitForEnd status");
    check(rv == 7, "thread return value");
  }
  check(atomicCount.GetValue() == 4000, "AtomicInt32 total");
  check(guardedCount == 4000, "Mutex-guarded total");

  EA::Thread::Semaphore sem(0);
  check(sem.Post(2) == 2, "Post(2)");
  check(sem.GetCount() == 2, "Semaphore count after Post(2)");
  check(sem.Wait(EA::Thread::kTimeoutImmediate) == 1, "first Wait");
  check(sem.Wait(EA::Thread::kTimeoutImmediate) == 0, "second Wait");
  check(sem.Wait(EA::Thread::kTimeoutImmediate) == EA::Thread::Semaphore::kResultTimeout,
        "third Wait times out");
  check(sem.GetCount() == 0, "Semaphore count after the waits");

  const EA::Thread::Version *v = EA::Thread::GetVersion();
  check(v->mMajor == 1 && v->mMinor == 32 && v->mPatch == 9, "GetVersion");
  check(EA::Thread::CheckVersion(1, 32, 9), "CheckVersion(1, 32, 9)");
  check(!EA::Thread::CheckVersion(1, 32, 8), "CheckVersion(1, 32, 8)");

  if (failures != 0)
    return 1;
  std::printf("eathread: ok\n");
  return 0;
}
