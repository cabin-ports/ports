/* C++ consumer: encodes 1152 samples (one Layer II frame) of a 1 kHz tone at
 * MPEG-1 and MPEG-2 LSF rates, then flushes a partial frame. */
#include <twolame.h>

#include <cmath>
#include <cstdio>
#include <cstring>

static int failures = 0;

#define CHECK(cond)                                         \
  do {                                                      \
    if (!(cond)) {                                          \
      std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
      ++failures;                                           \
    }                                                       \
  } while (0)

static void tone(short* pcm, int frames, int channels, int rate) {
  int i, c;
  for (i = 0; i < frames; ++i)
    for (c = 0; c < channels; ++c)
      pcm[i * channels + c] =
          (short)(10000.0 * std::sin(2.0 * 3.14159265358979 * 1000.0 * i / rate));
}

static void test_mpeg1_stereo(void) {
  static short pcm[1152 * 2];
  unsigned char out[4096];
  twolame_options* opts = twolame_init();
  int n;
  CHECK(opts != NULL);
  CHECK(twolame_set_num_channels(opts, 2) == 0);
  CHECK(twolame_set_in_samplerate(opts, 48000) == 0);
  CHECK(twolame_set_out_samplerate(opts, 48000) == 0);
  CHECK(twolame_set_bitrate(opts, 192) == 0);
  CHECK(twolame_init_params(opts) == 0);
  CHECK(twolame_get_version(opts) == TWOLAME_MPEG1);
  CHECK(std::strcmp(twolame_get_version_name(opts), "MPEG-1") == 0);
  CHECK(twolame_get_framelength(opts) == 576); /* 144 * 192000 / 48000 */

  tone(pcm, 1152, 2, 48000);
  n = twolame_encode_buffer_interleaved(opts, pcm, 1152, out, sizeof out);
  CHECK(n == 576);
  /* Sync, MPEG-1 Layer II without CRC, 192 kbit/s, 48 kHz, no padding. */
  CHECK(out[0] == 0xFF && out[1] == 0xFD && out[2] == 0xA4);

  /* Nothing is buffered after a whole frame. */
  CHECK(twolame_encode_flush(opts, out, sizeof out) == 0);
  /* Half a frame is held back until the flush pads and encodes it. */
  CHECK(twolame_encode_buffer_interleaved(opts, pcm, 576, out, sizeof out) == 0);
  n = twolame_encode_flush(opts, out, sizeof out);
  CHECK(n == 576 && out[0] == 0xFF && out[1] == 0xFD);

  twolame_close(&opts);
}

static void test_mpeg2_mono(void) {
  static short pcm[1152];
  unsigned char out[4096];
  twolame_options* opts = twolame_init();
  int n;
  CHECK(opts != NULL);
  CHECK(twolame_set_num_channels(opts, 1) == 0);
  CHECK(twolame_set_in_samplerate(opts, 24000) == 0);
  CHECK(twolame_set_out_samplerate(opts, 24000) == 0);
  CHECK(twolame_set_bitrate(opts, 64) == 0);
  CHECK(twolame_init_params(opts) == 0);
  CHECK(twolame_get_version(opts) == TWOLAME_MPEG2);
  CHECK(std::strcmp(twolame_get_version_name(opts), "MPEG-2 LSF") == 0);
  CHECK(twolame_get_framelength(opts) == 384); /* 144 * 64000 / 24000 */

  tone(pcm, 1152, 1, 24000);
  n = twolame_encode_buffer_interleaved(opts, pcm, 1152, out, sizeof out);
  CHECK(n == 384);
  /* Sync, MPEG-2 LSF Layer II without CRC. */
  CHECK(out[0] == 0xFF && out[1] == 0xF5);

  twolame_close(&opts);
}

static void test_invalid_samplerate(void) {
  twolame_options* opts = twolame_init();
  CHECK(opts != NULL);
  CHECK(twolame_set_num_channels(opts, 2) == 0);
  CHECK(twolame_set_in_samplerate(opts, 12345) == 0);
  CHECK(twolame_set_out_samplerate(opts, 12345) == 0);
  CHECK(twolame_init_params(opts) == -1);
  twolame_close(&opts);
}

static void test_version_strings(void) {
#ifdef _WIN32
  /* win32/configwin.h defines PACKAGE_VERSION as "unknown". */
  CHECK(std::strcmp(get_twolame_version(), "unknown") == 0);
#else
  CHECK(std::strcmp(get_twolame_version(), "0.4.0") == 0);
#endif
  CHECK(std::strcmp(get_twolame_url(), "http://www.twolame.org/") == 0);
}

int main(void) {
  test_mpeg1_stereo();
  test_mpeg2_mono();
  test_invalid_samplerate();
  test_version_strings();
  if (failures != 0) return 1;
  std::puts("libtwolame ok");
  return 0;
}
