#include <curl/curl.h>

#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define getcwd _getcwd
#else
#include <unistd.h>
#endif

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

struct text {
  char data[64];
  size_t length;
};

static size_t append(char *data, size_t size, size_t count, void *user) {
  struct text *text = (struct text *)user;
  if (size * count > sizeof(text->data) - text->length)
    return 0;
  memcpy(text->data + text->length, data, size * count);
  text->length += size * count;
  return size * count;
}

static int has_protocol(const curl_version_info_data *info, const char *name) {
  const char *const *protocol;
  for (protocol = info->protocols; *protocol; ++protocol)
    if (strcmp(*protocol, name) == 0)
      return 1;
  return 0;
}

/* Sets the URL to the file NAME in the current directory. */
static int set_file(CURLU *url, const char *name) {
  char path[4096] = "/";
  char *slash;
  if (!getcwd(path + 1, (int)(sizeof(path) - strlen(name) - 2)))
    return 0;
  strcat(path, "/");
  strcat(path, name);
  for (slash = strchr(path, '\\'); slash; slash = strchr(slash, '\\'))
    *slash = '/';
  return curl_url_set(url, CURLUPART_SCHEME, "file", 0) == CURLUE_OK &&
         curl_url_set(url, CURLUPART_PATH, path[1] == '/' ? path + 1 : path,
                      CURLU_URLENCODE) == CURLUE_OK;
}

int main(void) {
  static const char name[] = "curl port test.txt";
  const int features = CURL_VERSION_ASYNCHDNS | CURL_VERSION_BROTLI |
                       CURL_VERSION_HTTP2 | CURL_VERSION_IPV6 |
                       CURL_VERSION_LARGEFILE | CURL_VERSION_LIBZ |
                       CURL_VERSION_PSL | CURL_VERSION_SSL |
                       CURL_VERSION_THREADSAFE | CURL_VERSION_ZSTD;
  const curl_version_info_data *info;
  struct text text;
  FILE *file;
  CURLU *url;
  CURL *curl;

  CHECK(curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK);
  info = curl_version_info(CURLVERSION_NOW);
  CHECK(strcmp(info->version, LIBCURL_VERSION) == 0);
  CHECK((info->features & features) == features);
  CHECK(strncmp(info->ssl_version, "OpenSSL/", 8) == 0);
  CHECK(has_protocol(info, "https") && has_protocol(info, "ftp"));

  file = fopen(name, "wb");
  CHECK(file);
  CHECK(fputs("hello from a file", file) >= 0 && fclose(file) == 0);

  curl = curl_easy_init();
  url = curl_url();
  CHECK(curl && url && set_file(url, name));
  text.length = 0;
  CHECK(curl_easy_setopt(curl, CURLOPT_CURLU, url) == CURLE_OK);
  CHECK(curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append) == CURLE_OK);
  CHECK(curl_easy_setopt(curl, CURLOPT_WRITEDATA, &text) == CURLE_OK);
  CHECK(curl_easy_setopt(curl, CURLOPT_RANGE, "6-11") == CURLE_OK);
  CHECK(curl_easy_perform(curl) == CURLE_OK);
  CHECK(text.length == 6 && memcmp(text.data, "from a", 6) == 0);

  CHECK(remove(name) == 0);
  CHECK(curl_easy_perform(curl) == CURLE_FILE_COULDNT_READ_FILE);

  curl_easy_cleanup(curl);
  curl_url_cleanup(url);
  curl_global_cleanup();
  return 0;
}
