#include <c_str_span.h>
#include <c_str_spanConfig.h>
#include <stdio.h>
#include <string.h>

#define CHECK(c)                                                               \
  do {                                                                         \
    if (!(c)) {                                                                \
      printf("FAILED: %s (line %d)\n", #c, __LINE__);                          \
      return 1;                                                                \
    }                                                                          \
  } while (0)

int main(void) {
  az_span s = AZ_SPAN_FROM_STR("hello, world");
  az_span w = AZ_SPAN_FROM_STR("world");
  az_span sub;
  uint32_t u = 0;
  size_t idx = 99;
  uint8_t buf[8];
  az_span out;

  CHECK(az_span_size(s) == 12);
  CHECK(C_STR_SPAN_VERSION_MAJOR == 0 && C_STR_SPAN_VERSION_PATCH == 3);
  CHECK(C_STR_SPAN_VERSION_MINOR == 0 && strcmp(C_STR_SPAN_VERSION, "0.0.3") == 0);

  CHECK(az_span_atou32(AZ_SPAN_FROM_STR("4294967295"), &u) == AZ_OK);
  CHECK(u == 4294967295u);
  CHECK(az_span_atou32(AZ_SPAN_FROM_STR("12x"), &u) ==
        AZ_ERROR_UNEXPECTED_CHAR);
  CHECK(az_span_atou32(AZ_SPAN_FROM_STR("4294967296"), &u) ==
        AZ_ERROR_UNEXPECTED_CHAR);

  CHECK(az_span_find(s, w, &idx) == AZ_OK);
  CHECK(idx == 7);
  CHECK(az_span_find(s, AZ_SPAN_FROM_STR("xyz"), &idx) ==
        AZ_ERROR_ITEM_NOT_FOUND);

  out = az_span_create(buf, sizeof buf);
  CHECK(az_span_i32toa(out, -1234, &out) == AZ_OK);
  CHECK(az_span_size(out) == 8 - 5);
  CHECK(buf[0] == '-' && buf[1] == '1' && buf[2] == '2' && buf[3] == '3' &&
        buf[4] == '4');
  CHECK(az_span_i32toa(az_span_create(buf, 3), 12345, &out) ==
        AZ_ERROR_NOT_ENOUGH_SPACE);

  sub = az_span_slice(s, 7, 12);
  CHECK(az_span_is_content_equal(sub, w));
  CHECK(!az_span_is_content_equal(sub, AZ_SPAN_FROM_STR("World")));
  CHECK(az_span_size(az_span_slice_to_end(s, 5)) == 7);
  CHECK(az_span_is_content_equal_ignoring_case(sub, AZ_SPAN_FROM_STR("WORLD")));
  CHECK(!az_span_is_content_equal_ignoring_case(sub, AZ_SPAN_FROM_STR("WORLDS")));
  return 0;
}
