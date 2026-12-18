// As hwy/per_target.cc does, so that this TU's HWY_TARGETS matches the
// targets the library generates, including the portable fallback every
// CPU supports (EMU128, or SCALAR under GCC before 16).
#define HWY_COMPILE_ALL_ATTAINABLE
#define HWY_TEST_STANDALONE 1

#include <stdint.h>
#include <stdio.h>

#include "hwy/aligned_allocator.h"
#include "hwy/auto_tune.h"
#if HWY_CXX_LANG >= 201703L
#include "hwy/contrib/algo/count-inl.h"
#endif
#include "hwy/contrib/algo/find-inl.h"
#include "hwy/contrib/algo/minmax-inl.h"
#include "hwy/contrib/dot/dot-inl.h"
#include "hwy/contrib/image/image.h"
#include "hwy/contrib/sort/vqsort.h"
#include "hwy/contrib/thread_pool/topology.h"
#include "hwy/highway.h"
#include "hwy/per_target.h"
#include "hwy/stats.h"
#include "hwy/targets.h"
#include "hwy/tests/test_util-inl.h"

#if !HWY_ARCH_WASM
#include <atomic>
#include <thread>

#include "hwy/contrib/matvec/matvec-inl.h"
#include "hwy/contrib/thread_pool/thread_pool.h"
#endif

#if HWY_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>
#endif

static int failures = 0;

static void check(bool ok, const char* expr, int line) {
  if (!ok) {
    fprintf(stderr, "main.cc:%d: CHECK(%s) failed\n", line, expr);
    ++failures;
  }
}

#define CHECK(...) check((__VA_ARGS__), #__VA_ARGS__, __LINE__)

// Vector code for the static target, the best one this compile's
// baseline flags allow.
HWY_BEFORE_NAMESPACE();
namespace probe {
namespace HWY_NAMESPACE {
namespace hn = hwy::HWY_NAMESPACE;

size_t VectorBytes() { return hn::Lanes(hn::ScalableTag<uint8_t>()); }

#if !HWY_ARCH_WASM
void CheckMatVec() {
  // Exercise two 64-byte output chunks and a remainder row.
  if (16 % hn::Lanes(hn::ScalableTag<float>()) != 0) return;
  float mat[33 * 17] = {}, vec[17] = {};
  alignas(64) float out[33] = {};
  vec[0] = 2;
  vec[1] = 3;
  vec[16] = -1;
  for (size_t i = 0; i < 33; ++i) {
    mat[i * 17] = static_cast<float>(i + 1);
    mat[i * 17 + 1] = 2;
    mat[i * 17 + 16] = 1;
  }
  hwy::ThreadPool pool(0);
  hn::MatVec<33, 17>(mat, vec, out, pool);
  for (size_t i = 0; i < 33; ++i) CHECK(out[i] == 2 * i + 7);
}
#endif

void CheckAlgorithms() {
  const hn::ScalableTag<float> d;
  const float x[] = {2, -3, 4, 2, 7, -1, 0, 1, 4};
  const float y[] = {1, -1, 2, 3, 4, 5, 6, 7, 8};
#if HWY_CXX_LANG >= 201703L
  CHECK(hn::Count(d, 4.0f, x, 9) == 2);
#endif
  CHECK(hn::Find(d, -1.0f, x, 9) == 5);
  CHECK(hn::MinValue(d, x, 9) == -3);
  CHECK(hn::Dot::Compute<0>(d, x, y, 9) == 81);
}

// out[i] = a[i] * b[i] + c[i], whole vectors then a scalar tail; returns
// the sum of out.
int64_t MulAdd(const int32_t* HWY_RESTRICT a, const int32_t* HWY_RESTRICT b,
               const int32_t* HWY_RESTRICT c, int32_t* HWY_RESTRICT out,
               size_t n) {
  const hn::ScalableTag<int32_t> d;
  const size_t lanes = hn::Lanes(d);
  int64_t sum = 0;
  size_t i = 0;
  for (; i + lanes <= n; i += lanes) {
    const auto v = hn::Add(hn::Mul(hn::LoadU(d, a + i), hn::LoadU(d, b + i)),
                           hn::LoadU(d, c + i));
    hn::StoreU(v, d, out + i);
    sum += hn::ReduceSum(d, v);
  }
  for (; i < n; ++i) {
    out[i] = a[i] * b[i] + c[i];
    sum += out[i];
  }
  return sum;
}

}  // namespace HWY_NAMESPACE
}  // namespace probe
HWY_AFTER_NAMESPACE();

static void CheckStaticTarget() {
  const size_t n = 1003;  // not a multiple of any vector length
  auto a = hwy::AllocateAligned<int32_t>(n);
  auto b = hwy::AllocateAligned<int32_t>(n);
  auto c = hwy::AllocateAligned<int32_t>(n);
  auto out = hwy::AllocateAligned<int32_t>(n);
  CHECK(a && b && c && out);
  if (!(a && b && c && out)) return;
  CHECK(reinterpret_cast<uintptr_t>(a.get()) % HWY_ALIGNMENT == 0);

  int64_t want_sum = 0;
  for (size_t i = 0; i < n; ++i) {
    a[i] = static_cast<int32_t>(i % 97) - 48;
    b[i] = static_cast<int32_t>(i % 13) + 1;
    c[i] = 7 - static_cast<int32_t>(i % 5);
    out[i] = 0;
    want_sum += a[i] * b[i] + c[i];
  }
  CHECK(probe::HWY_NAMESPACE::MulAdd(a.get(), b.get(), c.get(), out.get(),
                                     n) == want_sum);
  size_t wrong = 0;
  for (size_t i = 0; i < n; ++i) wrong += out[i] != a[i] * b[i] + c[i];
  CHECK(wrong == 0);
}

// hwy/per_target.cc is compiled once per generated target through
// foreach_target.h and dispatched at run time; force each target the CPU
// supports in turn and check that the library dispatches to it.
static size_t CheckLibraryDispatch() {
  size_t tested = 0;
  bool saw_static = false;
  for (int64_t target : hwy::SupportedAndGeneratedTargets()) {
    hwy::SetSupportedTargetsForTest(target);
    CHECK(hwy::DispatchedTarget() == target);
    const size_t bytes = hwy::VectorBytes();
    CHECK(bytes != 0 && (bytes & (bytes - 1)) == 0);
    if (target == HWY_STATIC_TARGET) {
      saw_static = true;
      CHECK(bytes == probe::HWY_NAMESPACE::VectorBytes());
    }
    printf("%s: %zu-byte vectors\n", hwy::TargetName(target), bytes);
    ++tested;
  }
  hwy::SetSupportedTargetsForTest(0);
  CHECK(saw_static);
  return tested;
}

template <class T>
static bool Same(T a, T b) {
  return a == b;
}

// Highway's key/value equality compares only the key.
static bool Same(hwy::K32V32 a, hwy::K32V32 b) {
  return a.key == b.key && a.value == b.value;
}

static bool Same(hwy::K64V64 a, hwy::K64V64 b) {
  return a.key == b.key && a.value == b.value;
}

template <class T, class Order>
static void CheckOrder(T first, T second, T third, Order order) {
  const auto check_order = [&](const T* keys) {
    CHECK(Same(keys[0], first) && Same(keys[1], second) && Same(keys[2], third));
  };

  T keys[] = {third, first, second};
  hwy::VQSort(keys, 3, order);
  check_order(keys);

  T partial[] = {second, third, first};
  hwy::VQPartialSort(partial, 3, 2, order);
  check_order(partial);

  T selected[] = {third, first, second};
  hwy::VQSelect(selected, 3, 1, order);
  // With three distinct keys, the median and both partitions are unique.
  check_order(selected);
}

template <class T>
static void CheckOrders(T low, T mid, T high) {
  CheckOrder(low, mid, high, hwy::SortAscending());
  CheckOrder(high, mid, low, hwy::SortDescending());
}

static void CheckVQSort() {
  CheckOrders<int16_t>(-1, 0, 1);
  CheckOrders<int32_t>(-1, 0, 1);
  CheckOrders<int64_t>(-1, 0, 1);
  CheckOrders<uint16_t>(0, 1, 2);
  CheckOrders<uint32_t>(0, 1, 2);
  CheckOrders<uint64_t>(0, 1, 2);
  CheckOrders<float>(-1, 0, 1);
  if (hwy::HaveFloat64()) CheckOrders<double>(-1, 0, 1);
  if (hwy::HaveFloat16()) {
    CheckOrders(hwy::F16FromF32(-1), hwy::F16FromF32(0), hwy::F16FromF32(1));
  }
  if (HWY_IS_LITTLE_ENDIAN) CheckOrders<hwy::K32V32>({3, 1}, {2, 2}, {1, 3});
  if (hwy::DispatchedTarget() != HWY_SCALAR) {
    CheckOrders<hwy::uint128_t>({1, 0}, {2, 0}, {0, 1});
    CheckOrders<hwy::K64V64>({3, 1}, {2, 2}, {1, 3});
  }

  constexpr int n = 257;
  int32_t keys[n];
  for (int i = 0; i < n; ++i) keys[i] = (i * 97) % n;
  hwy::VQSort(keys, n, hwy::SortAscending());
  for (int i = 0; i < n; ++i) CHECK(keys[i] == i);

  hwy::CostDistribution costs;
  for (int i = 0; i < 5; ++i) costs.Notify(i == 1 ? 40.0 : 4.0);
  CHECK(costs.EstimateCost() == 4.0);
}

static void CheckImage() {
  hwy::Image<uint16_t> image(17, 2);
  image.MutableRow(0)[16] = 123;
  image.MutableRow(1)[0] = 456;
  CHECK(image.ConstRow(0)[16] == 123);
  image.ShrinkTo(1, 2);
  CHECK(image.xsize() == 1 && image.ysize() == 2);
  CHECK(image.ConstRow(1)[0] == 456);
}

static void CheckBytesEqual() {
  const unsigned char a[] = {1, 0, 2, 3};
  const unsigned char b[] = {1, 0, 3, 4};
  size_t pos = sizeof(a);
  CHECK(hwy::BytesEqual(a, b, 2));
  CHECK(!hwy::BytesEqual(a, b, sizeof(a), &pos));
  CHECK(pos == 2);
}

static void CheckStats() {
  hwy::Stats first, second;
  first.Notify(2);
  second.Notify(4);
  first.Assimilate(second);
  CHECK(first.Count() == 2);
  CHECK(first.Mean() == 3);
  CHECK(first.Variance() == 2);
  CHECK(!first.ToString().empty());
}

#if !HWY_ARCH_WASM
static void CheckThreadPool() {
  const size_t workers = hwy::ThreadPool::MaxThreads() ? 2 : 1;
  hwy::ThreadPool pool(workers - 1);
  CHECK(pool.NumWorkers() == workers);
  const auto caller = std::this_thread::get_id();
  std::atomic<unsigned> ran(0);
  pool.Run(0, workers, [&](uint64_t task, size_t worker) {
    if (task < workers && task == worker &&
        (worker == 0) == (std::this_thread::get_id() == caller))
      ran.fetch_or(1u << worker);
  });
  CHECK(ran.load() == (1u << workers) - 1);
}
#endif

int main() {
  CheckStaticTarget();
  probe::HWY_NAMESPACE::CheckAlgorithms();
  CheckVQSort();
  CheckImage();
  CheckBytesEqual();
  CheckStats();
#if !HWY_ARCH_WASM
  CheckThreadPool();
  probe::HWY_NAMESPACE::CheckMatVec();
  const size_t total = hwy::TotalLogicalProcessors();
  CHECK(total > 0 && total <= hwy::kMaxLogicalProcessors);
#if HWY_OS_WIN
  if (GetActiveProcessorGroupCount() == 1) {
    const hwy::Topology topology;
    if (!topology.packages.empty()) CHECK(topology.lps.size() == total);
  }
#endif
#endif
  const size_t tested = CheckLibraryDispatch();
#if HWY_ARCH_X86_64 || HWY_ARCH_ARM_A64
  // SSE2 or NEON is the baseline there, besides the portable fallback.
  CHECK(tested >= 2);
#else
  CHECK(tested >= 1);
#endif
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("ok");
  return 0;
}
