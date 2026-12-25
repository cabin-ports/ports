// The __float128 overloads, held to libquadmath's own conversions.
#include <boost/charconv.hpp>
#include <quadmath.h>

#include <cstdio>
#include <cstring>
#include <system_error>

namespace cc = boost::charconv;

int main() {
  // More digits than a long double holds.
  const char* text = "1.18973149535723176508575932662800702e+4932";
  const char* end = text + std::strlen(text);
  __float128 value = 0;
  cc::from_chars_result parsed = cc::from_chars(text, end, value);
  if (parsed.ec != std::errc() || parsed.ptr != end || value != strtoflt128(text, nullptr)) {
    std::fprintf(stderr, "FAIL: from_chars of the largest __float128\n");
    return 1;
  }

  const __float128 third = static_cast<__float128>(1) / 3;
  char buffer[cc::limits<__float128>::max_chars10 + 1] = {};
  cc::to_chars_result printed = cc::to_chars(buffer, buffer + sizeof buffer - 1, third);
  if (printed.ec != std::errc() || strtoflt128(buffer, nullptr) != third) {
    std::fprintf(stderr, "FAIL: to_chars of 1/3: %s\n", buffer);
    return 1;
  }
  value = 0;
  parsed = cc::from_chars(buffer, printed.ptr, value);
  if (parsed.ec != std::errc() || value != third) {
    std::fprintf(stderr, "FAIL: round trip of 1/3: %s\n", buffer);
    return 1;
  }
  return 0;
}
