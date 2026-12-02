// The C consumer: libfins's BCD conversions and PLC file-name checks, which
// need no PLC.
#include <fins/fins.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAILED line %d: %s\n", __LINE__, #cond);                         \
      failures++;                                                              \
    }                                                                          \
  } while (0)

int main(void) {
  char name83[13];

  CHECK(finslib_int_to_bcd(1234, FINS_DATA_TYPE_BCD16) == 0x1234);
  CHECK(finslib_bcd_to_int(0x1234, FINS_DATA_TYPE_BCD16) == 1234);
  CHECK(finslib_int_to_bcd(9999, FINS_DATA_TYPE_BCD16) == 0x9999);

  CHECK(finslib_int_to_bcd(12345678, FINS_DATA_TYPE_BCD32) == 0x12345678);
  CHECK(finslib_bcd_to_int(0x12345678, FINS_DATA_TYPE_BCD32) == 12345678);

  // Out of the BCD16 range 0..9999.
  CHECK(finslib_int_to_bcd(10000, FINS_DATA_TYPE_BCD16) == INT16_MAX);

  CHECK(finslib_valid_filename("DATA.BIN"));
  CHECK(!finslib_valid_filename(""));

  memset(name83, 'x', sizeof name83);
  CHECK(finslib_filename_to_83("DATA.BIN", name83) == FINS_RETVAL_SUCCESS);
  CHECK(strcmp(name83, "DATA    .BIN") == 0);

  if (failures == 0) {
    printf("fins C consumer: all checks passed\n");
  }
  return failures == 0 ? 0 : 1;
}
