// enGitsDataLib: header math helpers, an InterpolationCurve from the compiled
// library, and upstream's "ilog2" doctest case from edl/edl.h, run through
// the doctest implementation the library defines (edl/edl.cpp).
#include <edl/edl.h>
#include <edl/geometrytools.h>
#include <edl/interpolationcurve.h>
#include <edl/profile.h>
#include <edl/shortdeltavector.h>

#include <cmath>
#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc: check failed: %s\n", what);
    ++failures;
  }
}

bool close_to(double a, double b) { return std::fabs(a - b) < 1e-12; }

doctest::TestRunStats last_run = {};

// Records the run's totals; prints nothing.
struct Totals : doctest::IReporter {
  explicit Totals(const doctest::ContextOptions&) {}
  void report_query(const doctest::QueryData&) override {}
  void test_run_start() override {}
  void test_run_end(const doctest::TestRunStats& stats) override {
    last_run = stats;
  }
  void test_case_start(const doctest::TestCaseData&) override {}
  void test_case_reenter(const doctest::TestCaseData&) override {}
  void test_case_end(const doctest::CurrentTestCaseStats&) override {}
  void test_case_exception(const doctest::TestCaseException&) override {}
  void subcase_start(const doctest::SubcaseSignature&) override {}
  void subcase_end() override {}
  void log_assert(const doctest::AssertData&) override {}
  void log_message(const doctest::MessageData&) override {}
  void test_case_skipped(const doctest::TestCaseData&) override {}
};

}  // namespace

REGISTER_REPORTER("totals", 1, Totals);

int main() {
  check(ilog2(1u) == 0, "ilog2(1)");
  check(ilog2(1024u) == 10, "ilog2(1024)");
  check(ilog2(1025u) == 10, "ilog2(1025)");

  check(close_to(edl::rad2deg(M_PI), 180.0), "rad2deg(pi)");
  check(close_to(edl::deg2rad(90.0), M_PI / 2), "deg2rad(90)");

  check(edl::almostEqual(0.1 + 0.2, 0.3), "almostEqual(0.1 + 0.2, 0.3)");
  check(!edl::almostEqual(1.0, 1.0 + 1e-9), "!almostEqual(1, 1 + 1e-9)");

  using Deltas = ShortDeltaVector<std::uint64_t>;
  const std::uint64_t word = 0x0102030405060708ULL;
  const auto* native = reinterpret_cast<const unsigned char*>(&word);
  check(Deltas::m_IsBigEndian == (native[0] == 1), "native byte order");
  std::uint8_t bytes[8];
  Deltas::rawSet(word, bytes, 8);
  for (unsigned i = 0; i < 8; ++i)
    check(bytes[i] == 8 - i, "little-endian delta");
  check(Deltas::get(bytes, 8) == word, "read delta");

  // The constructor's default points are cleared; without sub-sampling the
  // curve is linear between (0, 0), (1, 1) and (2, 4).
  edl::InterpolationCurve curve;
  curve.clear();
  curve.addPoint(0, 0);
  curve.addPoint(1, 1);
  curve.addPoint(2, 4);
  curve.update();
  check(curve.numOriginalPoints() == 3, "numOriginalPoints");
  check(close_to(curve.minX(), 0) && close_to(curve.maxX(), 2), "minX/maxX");
  check(close_to(curve.interpolate(1.0), 1.0), "interpolate(1)");
  check(close_to(curve.interpolate(0.5), 0.5), "interpolate(0.5)");
  check(close_to(curve.interpolate(1.5), 2.5), "interpolate(1.5)");

  // edl/profile.h keeps time only where __cplusplus >= 201103L, and is a
  // stub otherwise; the line printed records which one this compiler takes.
  std::printf("Profile::size() = %d\n", edl::Profile::size());
#if __cplusplus >= 201103L
  check(edl::Profile::size() == 10, "Profile::size");
  edl::Profile::start(0);
  edl::Profile::stop(0);
  check(edl::Profile::time(0) >= 0, "Profile::time");
#else
  check(edl::Profile::size() == -1 && edl::Profile::time(0) == -1,
        "Profile stub");
#endif

  // edl/edl.h's "ilog2" case holds 34 CHECKs; each translation unit that
  // includes the header registers it, so it may run more than once.
  doctest::Context context;
  context.setOption("reporters", "totals");
  context.addFilter("test-case", "ilog2");
  check(context.run() == 0, "doctest run");
  check(last_run.numTestCasesPassingFilters >= 1, "ilog2 case ran");
  check(last_run.numAsserts ==
            34 * last_run.numTestCasesPassingFilters,
        "ilog2 assertion count");
  check(last_run.numAssertsFailed == 0, "ilog2 assertions passed");

  if (failures == 0) std::puts("engitsdatalib: all checks passed");
  return failures == 0 ? 0 : 1;
}
