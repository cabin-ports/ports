/* The C consumer: a version 1 symbol of "Hello, world!" at level M, its fixed
 * patterns, an explicit mask, and an oversized binary payload. */
#include <qrcodegen.h>

#include <stdio.h>
#include <string.h>

static int ok = 1;

static void check(int pass, const char *what) {
  if (!pass) {
    fprintf(stderr, "FAIL: %s\n", what);
    ok = 0;
  }
}

int main(void) {
  uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
  const char *text = "Hello, world!";

  /* 13 bytes fit version 1 at M (14 bytes) but not at Q (11 bytes). */
  check(qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM,
                             qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                             qrcodegen_Mask_AUTO, true),
        "encodeText M");
  check(qrcodegen_getSize(qr) == 21, "version 1 is 21 modules wide");
  check(qrcodegen_getModule(qr, 0, 0) && qrcodegen_getModule(qr, 3, 3) &&
            !qrcodegen_getModule(qr, 1, 1),
        "finder pattern");
  check(qrcodegen_getModule(qr, 20, 0) && qrcodegen_getModule(qr, 0, 20),
        "other finder corners");
  check(!qrcodegen_getModule(qr, 7, 7), "separator");
  check(qrcodegen_getModule(qr, 8, 6) && !qrcodegen_getModule(qr, 9, 6) &&
            qrcodegen_getModule(qr, 10, 6),
        "timing pattern");
  check(qrcodegen_getModule(qr, 8, 13), "dark module");
  check(!qrcodegen_getModule(qr, -1, 0) && !qrcodegen_getModule(qr, 21, 21),
        "outside is light");

  check(qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_QUARTILE,
                             qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                             qrcodegen_Mask_AUTO, true) &&
            qrcodegen_getSize(qr) == 25,
        "level Q needs version 2");
  check(qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_QUARTILE,
                             qrcodegen_VERSION_MIN, 1, qrcodegen_Mask_AUTO,
                             true) == false,
        "level Q does not fit version 1");

  /* An explicit mask changes the data modules but not the layout. */
  uint8_t qr2[qrcodegen_BUFFER_LEN_MAX];
  check(qrcodegen_encodeText(text, tmp, qr2, qrcodegen_Ecc_MEDIUM,
                             qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                             qrcodegen_Mask_2, true),
        "encodeText mask 2");
  check(qrcodegen_getSize(qr2) == 21 && qrcodegen_getModule(qr2, 8, 13),
        "mask 2 keeps the layout");

  /* 2953 bytes is the capacity of version 40 at L. */
  uint8_t data[qrcodegen_BUFFER_LEN_MAX];
  memset(data, 0, sizeof data);
  check(qrcodegen_encodeBinary(data, 2953, qr, qrcodegen_Ecc_LOW,
                               qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                               qrcodegen_Mask_AUTO, true) &&
            qrcodegen_getSize(qr) == 177,
        "version 40 holds 2953 bytes");
  check(qrcodegen_encodeBinary(data, 2954, qr, qrcodegen_Ecc_LOW,
                               qrcodegen_VERSION_MIN, qrcodegen_VERSION_MAX,
                               qrcodegen_Mask_AUTO, true) == false,
        "2954 bytes do not fit");

  return ok ? 0 : 1;
}
