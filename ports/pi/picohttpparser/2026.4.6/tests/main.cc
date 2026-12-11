#include <picohttpparser.h>

#include <cstddef>
#include <cstring>

int main() {
  const char req[] = "GET /index.html HTTP/1.1\r\nHost: example.com\r\nAccept: */*\r\n\r\n";
  const size_t len = sizeof(req) - 1;
  const char *method, *path;
  size_t method_len, path_len, num_headers = 8;
  int minor_version;
  phr_header headers[8];

  int rc = phr_parse_request(req, len, &method, &method_len, &path, &path_len, &minor_version, headers,
                             &num_headers, 0);
  if (rc != static_cast<int>(len)) return 1;
  if (method_len != 3 || std::memcmp(method, "GET", 3) != 0) return 2;
  if (path_len != 11 || std::memcmp(path, "/index.html", 11) != 0) return 3;
  if (minor_version != 1) return 4;
  if (num_headers != 2) return 5;
  if (headers[0].name_len != 4 || std::memcmp(headers[0].name, "Host", 4) != 0) return 6;
  if (headers[0].value_len != 11 || std::memcmp(headers[0].value, "example.com", 11) != 0) return 7;

  num_headers = 8;
  if (phr_parse_request(req, len - 2, &method, &method_len, &path, &path_len, &minor_version, headers,
                        &num_headers, 0) != -2)
    return 8;
  num_headers = 8;
  if (phr_parse_request("\x01 bad\r\n\r\n", 10, &method, &method_len, &path, &path_len, &minor_version, headers,
                        &num_headers, 0) != -1)
    return 9;
  return 0;
}
