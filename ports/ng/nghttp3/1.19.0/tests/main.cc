#include <nghttp3/nghttp3.h>

#include <cstring>

int main() {
  const uint64_t value = 0x0102030405060708ULL;
  const uint8_t wire[] = {0xc1, 2, 3, 4, 5, 6, 7, 8};
  uint8_t encoded[sizeof(wire)] = {};
  if (nghttp3_put_uvarint(encoded, value) != encoded + sizeof(wire) ||
      std::memcmp(encoded, wire, sizeof(wire)) != 0)
    return 1;

  uint64_t decoded = 0;
  if (nghttp3_get_uvarint(&decoded, wire) != wire + sizeof(wire) ||
      decoded != value)
    return 2;

  nghttp3_pri pri{2, 0};
  const uint8_t field[] = "i";
  if (nghttp3_pri_parse_priority(&pri, field, sizeof(field) - 1) != 0 ||
      pri.urgency != 2 || pri.inc != 1)
    return 3;

  const uint8_t invalid[] = "i=?2";
  if (nghttp3_pri_parse_priority(&pri, invalid, sizeof(invalid) - 1) !=
      NGHTTP3_ERR_INVALID_ARGUMENT)
    return 4;
  return 0;
}
