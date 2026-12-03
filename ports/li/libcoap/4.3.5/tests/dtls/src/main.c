/* The dtls feature's coap-3-mbedtls: Mbed TLS 3.6.7 supplies DTLS, TLS,
 * secure WebSockets and OSCORE, and coaps URIs split.  It opens no socket. */
#include <coap3/coap.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, int line, const char *what) {
  if (!ok) {
    fprintf(stderr, "dtls/src/main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr) != 0, __LINE__, #expr)

int main(void) {
  const char *text = "coaps://example.com/a";
  coap_uri_t uri;
  coap_tls_version_t *tls;
  char buffer[128];

  coap_startup();
  CHECK(coap_dtls_is_supported() == 1);
  CHECK(coap_tls_is_supported() == 1);
  CHECK(coap_wss_is_supported() == 1);
  CHECK(coap_dtls_psk_is_supported() == 1);
  CHECK(coap_dtls_pki_is_supported() == 1);
  CHECK(coap_dtls_pkcs11_is_supported() == 0);
  CHECK(coap_dtls_rpk_is_supported() == 0);
  CHECK(coap_oscore_is_supported() == 1);

  tls = coap_get_tls_library_version();
  CHECK(tls->type == COAP_TLS_LIBRARY_MBEDTLS);
  CHECK(tls->version == 0x03060700);
  CHECK(tls->built_version == 0x03060700);
  CHECK(strcmp(coap_string_tls_version(buffer, sizeof(buffer)),
               "TLS Library: Mbed TLS - runtime 3.6.7, libcoap built for 3.6.7") == 0);

  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == 0);
  CHECK(uri.scheme == COAP_URI_SCHEME_COAPS);
  CHECK(uri.port == 5684);
  CHECK(uri.path.length == 1 && uri.path.s[0] == 'a');
  coap_cleanup();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  return 0;
}
