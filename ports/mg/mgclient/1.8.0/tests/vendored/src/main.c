#include <mgclient.h>

#include <openssl/crypto.h>

#include <stdio.h>
#include <string.h>

int main(void) {
  mg_value *v = mg_value_make_string("vendored");
  if (mg_init() != MG_SUCCESS || strcmp(mg_client_version(), "1.8.0") != 0 ||
      mg_string_size(mg_value_string(v)) != 8 ||
      OPENSSL_version_major() != 4) {
    return 1;
  }
  mg_value_destroy(v);
  mg_finalize();
  puts("mgclient vendored ok");
  return 0;
}
