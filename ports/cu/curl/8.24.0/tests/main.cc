#include <curl/curl.h>

#include <iostream>
#include <string>

static std::string part(CURLU *url, CURLUPart which) {
  char *value = NULL;
  if (curl_url_get(url, which, &value, 0) != CURLUE_OK)
    return "(none)";
  const std::string text(value);
  curl_free(value);
  return text;
}

static int failures = 0;

static void expect(const std::string &got, const std::string &wanted) {
  if (got != wanted) {
    std::cerr << "got " << got << ", wanted " << wanted << '\n';
    ++failures;
  }
}

int main() {
  if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK)
    return 1;

  CURLU *url = curl_url();
  if (curl_url_set(url, CURLUPART_URL,
                   "https://user@Example.com:8443/a/b/../c?q=1#top",
                   0) != CURLUE_OK)
    return 1;
  expect(part(url, CURLUPART_USER), "user");
  expect(part(url, CURLUPART_PORT), "8443");
  expect(part(url, CURLUPART_PATH), "/a/c");
  expect(part(url, CURLUPART_QUERY), "q=1");
  expect(part(url, CURLUPART_PASSWORD), "(none)");

  // A relative reference is resolved like a redirect.
  if (curl_url_set(url, CURLUPART_URL, "../d?r=2", 0) != CURLUE_OK)
    return 1;
  expect(part(url, CURLUPART_PATH), "/d");
  expect(part(url, CURLUPART_QUERY), "r=2");
  if (curl_url_set(url, CURLUPART_URL, "https://[::1", 0) == CURLUE_OK)
    ++failures;
  curl_url_cleanup(url);

  CURL *curl = curl_easy_init();
  char *escaped = curl_easy_escape(curl, "a b/\xc3\xa9", 0);
  expect(escaped ? escaped : "(none)", "a%20b%2F%C3%A9");
  curl_free(escaped);
  if (curl_easy_setopt(curl, CURLOPT_URL, "nosuch://example.com/") !=
          CURLE_OK ||
      curl_easy_perform(curl) != CURLE_UNSUPPORTED_PROTOCOL)
    ++failures;
  curl_easy_cleanup(curl);

  if (curl_getdate("Thu, 01 Jan 1970 00:01:40 GMT", NULL) != 100)
    ++failures;
  curl_global_cleanup();
  return failures != 0;
}
