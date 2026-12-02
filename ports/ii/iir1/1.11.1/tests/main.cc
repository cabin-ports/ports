#include <Iir.h>

#include <cmath>
#include <cstdio>
#include <stdexcept>

static int failures = 0;

static void check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

int main() {
  Iir::Butterworth::LowPass<4> lp;
  lp.setup(1000.0, 50.0);
  double y = 0.0;
  for (int i = 0; i < 2000; ++i) y = lp.filter(1.0);
  check(std::fabs(y - 1.0) < 1e-6, "low-pass passes DC");

  Iir::Butterworth::HighPass<4> hp;
  hp.setup(1000.0, 50.0);
  for (int i = 0; i < 2000; ++i) y = hp.filter(1.0);
  check(std::fabs(y) < 1e-6, "high-pass blocks DC");

  lp.reset();
  bool quiet = true;
  for (int i = 0; i < 2000; ++i) {
    y = lp.filter(i % 2 ? -1.0 : 1.0);
    if (i >= 1900 && !(std::fabs(y) < 1e-6)) quiet = false;
  }
  check(quiet, "low-pass stops Nyquist");

  bool threw = false;
  Iir::Butterworth::LowPass<2> small;
  try {
    small.setup(8, 1000.0, 50.0);
  } catch (const std::invalid_argument &) {
    threw = true;
  }
  check(threw, "order above the template throws");

  // RBJ Audio-EQ-Cookbook low-pass; the getters return the unnormalized terms.
  const double fs = 48000.0, f0 = 1000.0, q = 0.7071;
  const double w0 = 2.0 * 3.14159265358979323846 * f0 / fs, c = std::cos(w0);
  const double alpha = std::sin(w0) / (2.0 * q);
  Iir::RBJ::LowPass r;
  r.setup(fs, f0, q);
  check(std::fabs(r.getA0() - (1.0 + alpha)) < 1e-12, "rbj a0");
  check(std::fabs(r.getB0() - (1.0 - c) / 2.0) < 1e-12, "rbj b0");
  check(std::fabs(r.getB1() - (1.0 - c)) < 1e-12, "rbj b1");
  check(std::fabs(r.getB2() - (1.0 - c) / 2.0) < 1e-12, "rbj b2");
  check(std::fabs(r.getA1() - (-2.0 * c)) < 1e-12, "rbj a1");
  check(std::fabs(r.getA2() - (1.0 - alpha)) < 1e-12, "rbj a2");

  if (failures == 0) std::printf("ok\n");
  return failures != 0;
}
