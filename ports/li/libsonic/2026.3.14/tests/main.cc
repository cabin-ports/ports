#include <sonic.h>

#include <cstdio>
#include <cstdlib>

#define RATE 22050
#define N (2 * RATE)

static short in[2 * N];
static short out[8 * N];

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                             \
    }                                                       \
  } while (0)

int main() {
  sonicStream s;
  int i, n, peak, lo, hi;

  /* Parameters round-trip exactly. */
  s = sonicCreateStream(RATE, 1);
  CHECK(s != NULL);
  CHECK(sonicGetSampleRate(s) == RATE);
  CHECK(sonicGetNumChannels(s) == 1);
  sonicSetSpeed(s, 2.0f);
  sonicSetPitch(s, 0.5f);
  sonicSetRate(s, 1.5f);
  sonicSetVolume(s, 0.8f);
  sonicSetQuality(s, 1);
  CHECK(sonicGetSpeed(s) == 2.0f);
  CHECK(sonicGetPitch(s) == 0.5f);
  CHECK(sonicGetRate(s) == 1.5f);
  CHECK(sonicGetVolume(s) == 0.8f);
  CHECK(sonicGetQuality(s) == 1);
  sonicDestroyStream(s);

  /* Unit speed, pitch, rate and volume copy the input through. */
  s = sonicCreateStream(RATE, 1);
  CHECK(s != NULL);
  for (i = 0; i < 100; i++) in[i] = (short)(i * 100);
  CHECK(sonicWriteShortToStream(s, in, 100));
  CHECK(sonicSamplesAvailable(s) == 100);
  CHECK(sonicReadShortFromStream(s, out, 100) == 100);
  for (i = 0; i < 100; i++) CHECK(out[i] == in[i]);
  sonicDestroyStream(s);

  /* Volume scales the samples. */
  s = sonicCreateStream(RATE, 1);
  CHECK(s != NULL);
  sonicSetVolume(s, 0.5f);
  for (i = 0; i < 100; i++) in[i] = 1000;
  CHECK(sonicWriteShortToStream(s, in, 100));
  CHECK(sonicFlushStream(s));
  n = sonicReadShortFromStream(s, out, 8 * N);
  CHECK(n >= 100);
  for (i = 0; i < 100; i++) CHECK(out[i] == 500);
  sonicDestroyStream(s);

  /* Doubling the speed of two seconds of tone leaves about one second. */
  /* A triangle wave of period 100 samples (220.5 Hz) and amplitude 8000. */
  for (i = 0; i < N; i++) {
    int p = i % 100;
    in[i] = (short)((p < 50 ? p : 100 - p) * 320 - 8000);
  }
  s = sonicCreateStream(RATE, 1);
  CHECK(s != NULL);
  sonicSetSpeed(s, 2.0f);
  CHECK(sonicWriteShortToStream(s, in, N));
  CHECK(sonicFlushStream(s));
  n = sonicReadShortFromStream(s, out, 8 * N);
  CHECK(n > 21600 && n < 22500);
  peak = 0;
  for (i = 0; i < n; i++) if (abs(out[i]) > peak) peak = abs(out[i]);
  CHECK(peak > 4000);
  sonicDestroyStream(s);

  /* A rate change keeps each stereo channel in its own samples. */
  for (i = 0; i < RATE; i++) {
    in[2 * i] = 1000;
    in[2 * i + 1] = -1000;
  }
  s = sonicCreateStream(RATE, 2);
  CHECK(s != NULL);
  CHECK(sonicGetNumChannels(s) == 2);
  sonicSetRate(s, 2.0f);
  CHECK(sonicWriteShortToStream(s, in, RATE));
  CHECK(sonicFlushStream(s));
  n = sonicReadShortFromStream(s, out, 4 * RATE);
  CHECK(n > 10000);
  lo = n / 4;
  hi = 3 * n / 4;
  for (i = lo; i < hi; i++) {
    CHECK(out[2 * i] > 500);
    CHECK(out[2 * i + 1] < -500);
  }
  sonicDestroyStream(s);

  /* The one-shot helper returns the sample count at unit settings. */
  for (i = 0; i < 1000; i++) in[i] = (short)i;
  CHECK(sonicChangeShortSpeed(in, 1000, 1.0f, 1.0f, 1.0f, 1.0f, 0, RATE, 1) == 1000);
  for (i = 0; i < 1000; i++) CHECK(in[i] == i);

  std::puts("ok");
  return 0;
}
