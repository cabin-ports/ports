#include <bdlpcre_regex.h>
#include <bsl_string.h>

#include <cstddef>
#include <cstdint>

int main() {
  // RegEx::isJitAvailable() reports a CPU assumption even without JIT.
  std::uint32_t jit = 1;
  if (pcre2_config_8(PCRE2_CONFIG_JIT, &jit) != 0 || jit != 0) return 1;

  using BloombergLP::bdlpcre::RegEx;
  RegEx re;
  bsl::string error;
  std::size_t offset = 0;
  if (re.prepare(&error, &offset, "^a+b$") != 0) return 2;
  if (re.match("aab", 3) != RegEx::k_STATUS_SUCCESS) return 3;
  if (re.match("aac", 3) != RegEx::k_STATUS_NO_MATCH) return 4;
  return 0;
}
