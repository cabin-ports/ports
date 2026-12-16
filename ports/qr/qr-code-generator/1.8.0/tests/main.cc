// The C++ consumer: the same symbol as the C consumer, the README's manual
// segment example, and the capacity error.
#include <qrcodegen.hpp>

#include <cstdint>
#include <cstdio>
#include <vector>

using qrcodegen::QrCode;
using qrcodegen::QrSegment;

static int ok = 1;

static void check(bool pass, const char *what) {
  if (!pass) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ok = 0;
  }
}

int main() {
  const QrCode q = QrCode::encodeText("Hello, world!", QrCode::Ecc::MEDIUM);
  check(q.getVersion() == 1 && q.getSize() == 21, "version 1, 21 modules");
  check(q.getErrorCorrectionLevel() == QrCode::Ecc::MEDIUM, "level M");
  check(q.getModule(0, 0) && q.getModule(3, 3) && !q.getModule(1, 1),
        "finder pattern");
  check(!q.getModule(7, 7), "separator");
  check(q.getModule(8, 6) && !q.getModule(9, 6) && q.getModule(10, 6),
        "timing pattern");
  check(q.getModule(8, 13), "dark module");
  check(!q.getModule(-1, 0) && !q.getModule(21, 21), "outside is light");

  const QrCode r = QrCode::encodeSegments(
      QrSegment::makeSegments("3141592653589793238462643383"),
      QrCode::Ecc::HIGH, 5, 5, 2, false);
  check(r.getVersion() == 5 && r.getSize() == 37 && r.getMask() == 2,
        "manual segments");

  bool threw = false;
  try {
    QrCode::encodeBinary(std::vector<std::uint8_t>(2954, 0), QrCode::Ecc::LOW);
  } catch (const qrcodegen::data_too_long &) {
    threw = true;
  }
  check(threw, "2954 bytes throw data_too_long");
  check(QrCode::encodeBinary(std::vector<std::uint8_t>(2953, 0),
                             QrCode::Ecc::LOW).getVersion() == 40,
        "2953 bytes fit version 40");

  return ok ? 0 : 1;
}
