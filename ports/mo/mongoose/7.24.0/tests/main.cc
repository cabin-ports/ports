// Offline checks from C++: the sandbox and CI probe allow no sockets.
#include <mongoose.h>

#include <cstdio>
#include <cstring>

static int failures = 0;

static void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

static bool eq(mg_str s, const char *want) {
  return s.len == std::strlen(want) && std::memcmp(s.buf, want, s.len) == 0;
}

int main() {
  static const char req[] = "GET /items?page=2 HTTP/1.0\r\nX-Id: 42\r\n\r\n";
  mg_http_message hm;
  check(mg_http_parse(req, sizeof req - 1, &hm) == static_cast<int>(sizeof req - 1),
        "http: parse length");
  check(eq(hm.method, "GET") && eq(hm.uri, "/items") && eq(hm.query, "page=2") &&
            eq(hm.proto, "HTTP/1.0"),
        "http: request line");
  mg_str *h = mg_http_get_header(&hm, "X-Id");
  check(h != NULL && eq(*h, "42"), "http: header");

  mg_str json = mg_str("{\"name\":\"\\u0041b\\nc\",\"n\":[3,5]}");
  char *name = mg_json_get_str(json, "$.name");
  check(name != NULL && std::strcmp(name, "Ab\nc") == 0, "json: escapes");
  mg_free(name);
  check(mg_json_get_long(json, "$.n[1]", 0) == 5, "json: array element");

  char b64[16];
  check(mg_base64_encode(reinterpret_cast<const unsigned char *>("hi"), 2, b64, sizeof b64) == 4 &&
            std::strcmp(b64, "aGk=") == 0,
        "base64: encode");

  check(mg_match(mg_str("/static/js/app.js"), mg_str("/static/#.js"), NULL), "match: #");
  check(mg_url_port("wss://h:9443/ws") == 9443, "url: port");

  if (failures != 0) return 1;
  std::puts("mongoose: ok");
  return 0;
}
