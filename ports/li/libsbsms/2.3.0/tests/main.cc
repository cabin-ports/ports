#include <sbsms.h>

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace _sbsms_;

static int failures = 0;
static const double EXPECT_SUMSQ = 473.779032;
static const double EXPECT_MAX = 0.51819241;

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond);                 \
      ++failures;                                                         \
    }                                                                     \
  } while (0)

// Feeds a fixed 440 Hz sine, 44.1 kHz, to both channels.
class SineSource : public SBSMSInterfaceSliding {
 public:
  SineSource(Slide *rate, Slide *pitch, SampleCountType n, long pre,
             SBSMSQuality *q)
      : SBSMSInterfaceSliding(rate, pitch, false, n, pre, q), pos_(0), left_(n) {}

  virtual long samples(audio *buf, long n) {
    long m = n < left_ ? n : (long)left_;
    for (long i = 0; i < m; ++i, ++pos_) {
      float v = 0.5f * (float)std::sin(2.0 * 3.14159265358979 * 440.0 * pos_ / 44100.0);
      buf[i][0] = v;
      buf[i][1] = v;
    }
    left_ -= m;
    return m;
  }

 private:
  long pos_;
  SampleCountType left_;
};

// Hands the resampler one 2000-sample 440 Hz frame to stretch by 2, then ends.
struct OneFrame {
  audio *buf;
  bool given;
};

static long giveFrame(void *data, SBSMSFrame *frame) {
  OneFrame *f = (OneFrame *)data;
  frame->ratio0 = frame->ratio1 = 2.0f;
  frame->buf = f->buf;
  frame->size = f->given ? 0 : 2000;
  f->given = true;
  return frame->size;
}

int main() {
  SBSMSQuality quality(&SBSMSQualityStandard);
  CHECK(quality.getFrameSize() == 384);
  CHECK(quality.getMaxPresamples() == 19584);

  Slide slow(SlideConstant, 0.5f);
  CHECK(slow.getStretch(0.0f) == 2.0f);
  CHECK(slow.getTotalStretch() == 2.0f);
  CHECK(slow.getStretchedTime(0.25f) == 0.5f);
  CHECK(slow.getInverseStretchedTime(0.5f) == 0.25f);
  Slide identity(SlideIdentity);
  CHECK(identity.getRate() == 1.0f);

  // Stretch 1.5 of 8 frames of input.
  const SampleCountType nIn = 384 * 8;
  Slide rate(SlideConstant, 1.0f / 1.5f);
  Slide pitch(SlideConstant, 1.0f);
  SineSource src(&rate, &pitch, nIn, 0, &quality);
  CHECK(src.getSamplesToInput() == nIn);
  CHECK(src.getSamplesToOutput() == 4608);

  SBSMS sbsms(2, &quality, true);
  CHECK(sbsms.getError() == SBSMSErrorNone);
  CHECK(sbsms.getInputFrameSize() == 384);

  audio *out = new audio[4608];
  long got = sbsms.read(&src, out, 4608);
  CHECK(got == 4608);

  double sumsq = 0.0, maxAbs = 0.0;
  bool finite = true;
  int crossings = 0;
  for (long i = 0; i < got; ++i) {
    float l = out[i][0];
    if (!(std::fabs(l) < 1e9f) || !(std::fabs(out[i][1]) < 1e9f)) finite = false;
    sumsq += (double)l * l;
    if (std::fabs(l) > maxAbs) maxAbs = std::fabs(l);
    if (i >= 1000 && i < 4000 && (out[i - 1][0] < 0.0f) != (l < 0.0f)) ++crossings;
  }
  delete[] out;
  std::printf("sumsq=%.9g max=%.9g crossings=%d\n", sumsq, maxAbs, crossings);
  CHECK(finite);
  // The stretch keeps the pitch: a 440 Hz sine crosses zero about 59.9 times
  // in 3000 samples at 44.1 kHz.
  CHECK(crossings >= 58 && crossings <= 62);
  // Pinned from a run; tolerances absorb compilers and libms that round
  // differently.
  CHECK(std::fabs(sumsq - EXPECT_SUMSQ) < 1e-3 * EXPECT_SUMSQ);
  CHECK(std::fabs(maxAbs - EXPECT_MAX) < 1e-3);

  // Resampler: stretching by 2 halves the 440 Hz pitch (about 29.9 crossings
  // in 3000 samples) and keeps the amplitude.
  OneFrame one;
  one.buf = new audio[2000];
  one.given = false;
  for (int i = 0; i < 2000; ++i) {
    one.buf[i][0] = one.buf[i][1] =
        0.5f * (float)std::sin(2.0 * 3.14159265358979 * 440.0 * i / 44100.0);
  }
  Resampler resampler(giveFrame, &one, SlideConstant);
  audio *rs = new audio[4000];
  CHECK(resampler.read(rs, 4000) == 4000);
  int rsCross = 0;
  double rsMax = 0.0;
  for (int i = 1; i < 4000; ++i) {
    if (std::fabs(rs[i][0]) > rsMax) rsMax = std::fabs(rs[i][0]);
    if (i >= 500 && i < 3500 && (rs[i - 1][0] < 0.0f) != (rs[i][0] < 0.0f)) ++rsCross;
  }
  std::printf("resample crossings=%d max=%.9g\n", rsCross, rsMax);
  CHECK(rsCross >= 28 && rsCross <= 32);
  CHECK(std::fabs(rsMax - 0.5) < 0.02);
  delete[] rs;
  delete[] one.buf;

  if (failures) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("ok");
  return 0;
}
