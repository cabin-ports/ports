/* Throwaway check: a real HTTPS request with the default certificates. */
#include <curl/curl.h>

#include <stdio.h>

static size_t count(char *data, size_t size, size_t number, void *user) {
  (void)data;
  *(size_t *)user += size * number;
  return size * number;
}

static CURLcode get(const char *url, struct curl_slist *connect_to,
                    long *status, long *version, size_t *length) {
  char error[CURL_ERROR_SIZE] = "";
  CURL *curl = curl_easy_init();
  CURLcode result;
  *length = 0;
  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, count);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, length);
  curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, error);
  curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);
  curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);
  curl_easy_setopt(curl, CURLOPT_CONNECT_TO, connect_to);
  result = curl_easy_perform(curl);
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, status);
  curl_easy_getinfo(curl, CURLINFO_HTTP_VERSION, version);
  fprintf(stderr, "== %s: %d %s, status %ld, http version %ld, %lu bytes\n",
          url, (int)result, error, *status, *version, (unsigned long)*length);
  curl_easy_cleanup(curl);
  return result;
}

int main(void) {
  long status = 0, version = 0;
  size_t length = 0;
  int failures = 0;
  struct curl_slist *wrong;

  curl_global_init(CURL_GLOBAL_DEFAULT);
  fprintf(stderr, "== %s\n", curl_version());
  if (get("https://github.com/", NULL, &status, &version, &length) !=
          CURLE_OK ||
      status != 200 || version != CURL_HTTP_VERSION_2_0 || length < 1000)
    ++failures;

  /* github.com's address under another name: the certificate must not fit. */
  wrong = curl_slist_append(NULL, "wrong.example:443:github.com:443");
  if (get("https://wrong.example/", wrong, &status, &version, &length) !=
      CURLE_PEER_FAILED_VERIFICATION)
    ++failures;
  curl_slist_free_all(wrong);
  curl_global_cleanup();
  return failures;
}
