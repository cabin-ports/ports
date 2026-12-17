#include <nghttp3/nghttp3.h>

#include <string.h>

#ifndef NGHTTP3_STATICLIB
#error "Static nghttp3 consumers need NGHTTP3_STATICLIB"
#endif

int main(void) {
  const nghttp3_info *version = nghttp3_version(0x011300);
  if (!version || version->version_num != 0x011300 ||
      strcmp(version->version_str, "1.19.0") != 0 || nghttp3_version(0x011301))
    return 1;

  nghttp3_pri pri = {NGHTTP3_DEFAULT_URGENCY, 0};
  const uint8_t field[] = "u=1, i";
  if (nghttp3_pri_parse_priority(&pri, field, sizeof(field) - 1) != 0 ||
      pri.urgency != 1 || pri.inc != 1)
    return 2;

  const uint8_t invalid[] = "u=8";
  if (nghttp3_pri_parse_priority(&pri, invalid, sizeof(invalid) - 1) !=
      NGHTTP3_ERR_INVALID_ARGUMENT)
    return 3;
  return 0;
}
