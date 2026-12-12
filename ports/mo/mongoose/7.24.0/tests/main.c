/* Offline checks: the sandbox and CI probe allow no sockets, so this tests
   the parsers and helpers that need none. */
#include <mongoose.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

static int eq(struct mg_str s, const char *want) {
  return s.len == strlen(want) && memcmp(s.buf, want, s.len) == 0;
}

static void test_http(void) {
  static const char req[] =
      "POST /api/v1?id=7&name=a%20b HTTP/1.1\r\n"
      "Host: example.com\r\n"
      "Content-Length: 5\r\n"
      "\r\n"
      "hello";
  const int head_len = (int) (sizeof req - 1 - 5);
  struct mg_http_message hm;
  struct mg_str *h;
  char var[16];

  check(mg_http_parse(req, sizeof req - 1, &hm) == head_len, "http: parse length");
  check(eq(hm.method, "POST") && eq(hm.uri, "/api/v1"), "http: method and uri");
  check(eq(hm.query, "id=7&name=a%20b") && eq(hm.proto, "HTTP/1.1"),
        "http: query and proto");
  check(eq(hm.body, "hello") && hm.message.len == sizeof req - 1, "http: body");
  h = mg_http_get_header(&hm, "host");
  check(h != NULL && eq(*h, "example.com"), "http: Host header");
  check(mg_http_get_header(&hm, "Accept") == NULL, "http: missing header");
  check(mg_http_get_var(&hm.query, "name", var, sizeof var) == 3 &&
            strcmp(var, "a b") == 0,
        "http: query var");

  check(mg_http_parse("GET / HTTP/1.1\r\nHost: h\r\n", 25, &hm) == 0,
        "http: incomplete request");
  check(mg_http_parse("GET / FOO/1.1\r\n\r\n", 17, &hm) == -1,
        "http: bad version");
}

static void test_url(void) {
  const char *url = "http://user:pass@foo.com:8080/x?q=1";

  check(mg_url_port(url) == 8080, "url: explicit port");
  check(mg_url_port("https://example.com") == 443, "url: https port");
  check(mg_url_port("mqtt://broker") == 1883, "url: mqtt port");
  check(eq(mg_url_host(url), "foo.com"), "url: host");
  check(eq(mg_url_user(url), "user") && eq(mg_url_pass(url), "pass"),
        "url: credentials");
  check(strcmp(mg_url_uri(url), "/x?q=1") == 0, "url: uri");
  check(strcmp(mg_url_uri("http://foo.com"), "/") == 0, "url: default uri");
  check(mg_url_is_ssl("wss://h/") && !mg_url_is_ssl("http://h/"), "url: ssl");
}

static void test_json(void) {
  struct mg_str json =
      mg_str("{\"a\":[1,2,42],\"b\":\"x\\\"y\",\"c\":true,\"d\":{\"e\":1.5}}");
  int toklen = 0;
  bool flag = false;
  double num = 0;
  char *s;

  check(mg_json_get(json, "$.a", &toklen) == 5 && toklen == 8, "json: get");
  check(mg_json_get_long(json, "$.a[2]", -1) == 42, "json: array element");
  check(mg_json_get_long(json, "$.a[3]", -1) == -1, "json: default");
  check(mg_json_get_bool(json, "$.c", &flag) && flag, "json: bool");
  check(mg_json_get_num(json, "$.d.e", &num) && num == 1.5, "json: number");
  check(mg_json_get(json, "$.z", NULL) == MG_JSON_NOT_FOUND, "json: not found");
  s = mg_json_get_str(json, "$.b");
  check(s != NULL && strcmp(s, "x\"y") == 0, "json: unescaped string");
  mg_free(s);
}

static void test_base64(void) {
  char buf[16];

  check(mg_base64_encode((const unsigned char *) "foobar", 6, buf, sizeof buf) == 8 &&
            strcmp(buf, "Zm9vYmFy") == 0,
        "base64: encode");
  check(mg_base64_encode((const unsigned char *) "fo", 2, buf, sizeof buf) == 4 &&
            strcmp(buf, "Zm8=") == 0,
        "base64: encode with padding");
  check(mg_base64_decode("Zm9vYmE=", 8, buf, sizeof buf) == 5 &&
            strcmp(buf, "fooba") == 0,
        "base64: decode");
  check(mg_base64_decode("Zm9v!mE=", 8, buf, sizeof buf) == 0,
        "base64: invalid input");
}

static void test_match(void) {
  struct mg_str caps[2];

  check(mg_match(mg_str("/api/v1"), mg_str("/api/*"), caps) &&
            eq(caps[0], "v1"),
        "match: * with capture");
  check(!mg_match(mg_str("/api/v1/users"), mg_str("/api/*"), NULL),
        "match: * stops at /");
  check(mg_match(mg_str("/api/v1/users"), mg_str("/api/#"), NULL),
        "match: # crosses /");
  check(mg_match(mg_str("abc"), mg_str("a?c"), NULL) &&
            !mg_match(mg_str("abbc"), mg_str("a?c"), NULL),
        "match: ?");
}

int main(void) {
  check(strcmp(MG_VERSION, "7.24") == 0, "version");
  test_http();
  test_url();
  test_json();
  test_base64();
  test_match();
  if (failures != 0) return 1;
  puts("mongoose: ok");
  return 0;
}
