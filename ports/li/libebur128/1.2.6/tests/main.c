#include <ebur128.h>

#include <math.h>
#include <stdio.h>

#define RATE 48000
#define SECONDS 20
#define CHUNK 4800

/* EBU Tech 3341 case 1: a stereo 1 kHz sine at -23 dBFS reads -23.0 LUFS. */
#define AMPLITUDE 0.0707945784384138 /* 10^(-23/20) */
#define PI 3.14159265358979323846

static int failures;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "check failed: %s (line %d)\n", #cond, __LINE__);      \
      failures++;                                                            \
    }                                                                        \
  } while (0)

int main(void) {
  static double buf[CHUNK * 2];
  ebur128_state* st;
  double loudness = 0, sample_peak = 0, true_peak = 0;
  int major = 0, minor = 0, patch = 0;
  long frame = 0;
  int i, ch;

  ebur128_get_version(&major, &minor, &patch);
  CHECK(major == 1 && minor == 2 && patch == 6);

  st = ebur128_init(2, RATE, EBUR128_MODE_I | EBUR128_MODE_SAMPLE_PEAK);
  CHECK(st != NULL);
  if (st == NULL) {
    return 1;
  }

  while (frame < (long) RATE * SECONDS) {
    for (i = 0; i < CHUNK; i++, frame++) {
      double s = AMPLITUDE * sin(2 * PI * 1000.0 * (double) (frame % RATE) / RATE);
      buf[2 * i] = s;
      buf[2 * i + 1] = s;
    }
    CHECK(ebur128_add_frames_double(st, buf, CHUNK) == EBUR128_SUCCESS);
  }

  CHECK(ebur128_loudness_global(st, &loudness) == EBUR128_SUCCESS);
  CHECK(fabs(loudness - (-23.0)) < 0.1);

  /* Sample index 12 of each 48-sample cycle is sin(pi/2): the peak is exact. */
  for (ch = 0; ch < 2; ch++) {
    CHECK(ebur128_sample_peak(st, (unsigned int) ch, &sample_peak) == EBUR128_SUCCESS);
    CHECK(fabs(sample_peak - AMPLITUDE) < 1e-9);
  }

  CHECK(ebur128_set_channel(st, 5, EBUR128_LEFT) ==
        EBUR128_ERROR_INVALID_CHANNEL_INDEX);

  ebur128_destroy(&st);
  CHECK(st == NULL);

  /* A 12 kHz sine has 4 samples per cycle; at phase pi/4 every sample magnitude is
     0.5 * sin(pi/4) = 0.3536, while the oversampled peak is near 0.5. */
  st = ebur128_init(1, RATE, EBUR128_MODE_TRUE_PEAK);
  CHECK(st != NULL);
  if (st == NULL) {
    return 1;
  }
  for (i = 0; i < CHUNK; i++) {
    buf[i] = 0.5 * sin(2 * PI * 12000.0 * (double) i / RATE + PI / 4);
  }
  CHECK(ebur128_add_frames_double(st, buf, CHUNK) == EBUR128_SUCCESS);
  CHECK(ebur128_sample_peak(st, 0, &sample_peak) == EBUR128_SUCCESS);
  CHECK(fabs(sample_peak - 0.5 * sin(PI / 4)) < 1e-9);
  CHECK(ebur128_true_peak(st, 0, &true_peak) == EBUR128_SUCCESS);
  CHECK(fabs(true_peak - 0.5) < 0.01);
  ebur128_destroy(&st);

  if (failures == 0) {
    puts("libebur128 C test passed");
  }
  return failures != 0;
}
