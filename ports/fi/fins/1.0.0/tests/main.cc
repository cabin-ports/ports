// The C++ consumer: fins.h declares no extern "C" linkage, so the include is
// wrapped here.
extern "C" {
#include <fins/fins.h>
}

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool ok, int line) {
    if (!ok) {
        std::printf("FAILED line %d\n", line);
        ++failures;
    }
}

}  // namespace

#define CHECK(cond) check((cond), __LINE__)

int main() {
    CHECK(finslib_int_to_bcd(42, FINS_DATA_TYPE_BCD16) == 0x0042u);
    CHECK(finslib_bcd_to_int(0x0042u, FINS_DATA_TYPE_BCD16) == 42);

    CHECK(finslib_int_to_bcd(99999999, FINS_DATA_TYPE_BCD32) == 0x99999999u);
    CHECK(finslib_bcd_to_int(0x00100000u, FINS_DATA_TYPE_BCD32) == 100000);

    // Out of the BCD16 range 0..9999.
    CHECK(finslib_int_to_bcd(-1, FINS_DATA_TYPE_BCD16) == INT16_MAX);

    CHECK(finslib_valid_filename("LOG.TXT"));
    CHECK(!finslib_valid_filename(""));

    char name83[13] = {};
    CHECK(finslib_filename_to_83("LOG.TXT", name83) == FINS_RETVAL_SUCCESS);
    CHECK(std::string(name83) == "LOG     .TXT");

    if (failures == 0) {
        std::printf("fins C++ consumer: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
