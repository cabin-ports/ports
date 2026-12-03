#include <ebur128.h>

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr int kRate = 48000;
constexpr int kSeconds = 20;
constexpr int kChunk = 4800;
constexpr double kPi = 3.14159265358979323846;

int failures = 0;

void check(bool ok, const char* what, int line) {
  if (!ok) {
    std::fprintf(stderr, "check failed: %s (line %d)\n", what, line);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

// A stereo 1 kHz sine at the given amplitude, fed in chunks.
ebur128_state* measure(double amplitude, int mode) {
  ebur128_state* st = ebur128_init(2, kRate, mode);
  CHECK(st != nullptr);
  if (st == nullptr) {
    return nullptr;
  }
  std::vector<double> buf(kChunk * 2);
  long frame = 0;
  while (frame < static_cast<long>(kRate) * kSeconds) {
    for (int i = 0; i < kChunk; ++i, ++frame) {
      const double s =
          amplitude * std::sin(2 * kPi * 1000.0 * (frame % kRate) / kRate);
      buf[2 * i] = s;
      buf[2 * i + 1] = s;
    }
    CHECK(ebur128_add_frames_double(st, buf.data(), kChunk) == EBUR128_SUCCESS);
  }
  return st;
}

}  // namespace

int main() {
  // EBU Tech 3341 case 2: a stereo 1 kHz sine at -33 dBFS reads -33.0 LUFS.
  const double amplitude = 0.0223872113856834;  // 10^(-33/20)
  ebur128_state* a = measure(amplitude, EBUR128_MODE_I | EBUR128_MODE_SAMPLE_PEAK);
  ebur128_state* b = measure(amplitude, EBUR128_MODE_I);
  if (a == nullptr || b == nullptr) {
    return 1;
  }

  double loudness = 0;
  CHECK(ebur128_loudness_global(a, &loudness) == EBUR128_SUCCESS);
  CHECK(std::fabs(loudness - (-33.0)) < 0.1);

  double peak = 0;
  CHECK(ebur128_sample_peak(a, 1, &peak) == EBUR128_SUCCESS);
  CHECK(std::fabs(peak - amplitude) < 1e-9);

  // Two identical programs measured together read the same loudness.
  ebur128_state* both[2] = {a, b};
  double combined = 0;
  CHECK(ebur128_loudness_global_multiple(both, 2, &combined) == EBUR128_SUCCESS);
  CHECK(std::fabs(combined - (-33.0)) < 0.1);

  ebur128_destroy(&a);
  ebur128_destroy(&b);
  CHECK(a == nullptr && b == nullptr);

  if (failures == 0) {
    std::puts("libebur128 C++ test passed");
  }
  return failures != 0;
}
