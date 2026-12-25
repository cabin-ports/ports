#include <libpq-fe.h>
#include <openssl/crypto.h>
#include <stdio.h>
#include <string.h>

/* The hash goes through that OpenSSL. */
int main(void) {
  char *hash = PQencryptPassword("secret", "joe");
  const int same =
      hash && strcmp(hash, "md5c59ec932d911ffdf487595b5a2adf973") == 0;
  PQfreemem(hash);
  /* Where the port's own build looks for its configuration. */
  if (!same || !strstr(OpenSSL_version(OPENSSL_DIR), "/usr/local/ssl")) {
    fprintf(stderr, "%s\n", OpenSSL_version(OPENSSL_DIR));
    return 1;
  }
  return 0;
}
