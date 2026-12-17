#include <igtl_string.h>
#include <string.h>

int main(void) {
  igtl_string_header header = {IANA_TYPE_US_ASCII, 4};
  const unsigned char wire[] = {0, 3, 0, 4};
  char text[] = "PING";

  igtl_string_convert_byte_order(&header);
  if (sizeof header != sizeof wire || memcmp(&header, wire, sizeof wire))
    return 1;
  if (igtl_string_get_crc(&header, text) != 0xc3f966a481cc8bbaULL)
    return 2;

  igtl_string_convert_byte_order(&header);
  return header.encoding != IANA_TYPE_US_ASCII ||
         igtl_string_get_string_length(&header) != 4;
}
