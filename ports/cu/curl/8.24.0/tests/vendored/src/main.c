#include <curl/curl.h>

#include <openssl/crypto.h>

#include <stdio.h>
#include <string.h>

int main(void) {
  const curl_version_info_data *info;
  if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
    return 1;
  info = curl_version_info(CURLVERSION_NOW);
  if (strcmp(info->version, "8.24.0") != 0 ||
      strcmp(info->ssl_version, "OpenSSL/4.1.1") != 0 ||
      OPENSSL_version_major() != 4) {
    fprintf(stderr, "curl %s with %s\n", info->version, info->ssl_version);
    return 1;
  }
  curl_global_cleanup();
  return 0;
}
