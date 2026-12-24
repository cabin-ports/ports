#include <cstddef>
#include <iostream>
#include <string>

#include <libpsl.h>

int main() {
  const psl_ctx_t *psl = psl_builtin();
  if (psl == NULL) {
    std::cerr << "no built-in list\n";
    return 1;
  }
  const char *domain = psl_registrable_domain(psl, "www.example.co.uk");
  if (domain == NULL || std::string(domain) != "example.co.uk") {
    std::cerr << "registrable domain: " << (domain ? domain : "none") << '\n';
    return 1;
  }
  if (psl_is_cookie_domain_acceptable(psl, "www.example.co.uk", "co.uk")) {
    std::cerr << "a cookie for all of .co.uk was accepted\n";
    return 1;
  }
  return 0;
}
