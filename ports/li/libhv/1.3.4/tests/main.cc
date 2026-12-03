#include "HttpMessage.h"
#include "HttpParser.h"
#include "WebSocketParser.h"
#include "base64.h"
#include "hstring.h"
#include "http_content.h"
#include "hurl.h"
#include "wsdef.h"

#include <cstdio>
#include <memory>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

// No sockets: messages are built, dumped and parsed back in memory.
static void http() {
  HttpRequest req;
  req.SetMethod("POST");
  req.SetUrl("http://example.com:8080/api/my%20users?id=42&tag=a+b");
  hv::Json body;
  body["name"] = "libhv";
  body["n"] = 3;
  CHECK(req.Json(body) == 200);
  const std::string wire = req.Dump(true, true);
  const std::string json = "{\n  \"n\": 3,\n  \"name\": \"libhv\"\n}";
  CHECK(wire ==
        "POST /api/my%20users?id=42&tag=a+b HTTP/1.1\r\n"
        "Accept: */*\r\n"
        "Content-Length: 31\r\n"
        "Content-Type: application/json\r\n"
        "Host: example.com:8080\r\n"
        "User-Agent: " DEFAULT_HTTP_USER_AGENT "\r\n"
        "\r\n" +
            json);
  CHECK(req.port == 8080);
  CHECK(req.host == "example.com");

  std::unique_ptr<HttpParser> server(HttpParser::New(HTTP_SERVER, HTTP_V1));
  HttpRequest parsed;
  CHECK(server->InitRequest(&parsed) == 0);
  CHECK(server->FeedRecvData(wire.data(), wire.size()) == (int)wire.size());
  CHECK(server->IsComplete());
  CHECK(parsed.method == HTTP_POST);
  CHECK(std::string(parsed.Method()) == "POST");
  parsed.ParseUrl();
  CHECK(parsed.Path() == "/api/my users");
  CHECK(parsed.GetParam("id") == "42");
  CHECK(parsed.GetParam("tag") == "a b");
  CHECK(parsed.Host() == "example.com:8080");
  CHECK(parsed.ContentType() == APPLICATION_JSON);
  CHECK(parsed.Body() == json);
  CHECK(parsed.GetString("name") == "libhv");
  CHECK(parsed.GetInt("n") == 3);

  HttpResponse res;
  res.status_code = HTTP_STATUS_NOT_FOUND;
  res.String("missing");
  CHECK(res.Dump(false, true) == "HTTP/1.1 404 Not Found\r\n\r\nmissing");
  const std::string reply = res.Dump(true, true);
  std::unique_ptr<HttpParser> client(HttpParser::New(HTTP_CLIENT, HTTP_V1));
  HttpResponse got;
  CHECK(client->InitResponse(&got) == 0);
  CHECK(client->FeedRecvData(reply.data(), reply.size()) == (int)reply.size());
  CHECK(client->IsComplete());
  CHECK(got.status_code == HTTP_STATUS_NOT_FOUND);
  CHECK(got.GetHeader("content-type") == "text/plain");
  CHECK(got.GetHeader("Content-Length") == "7");
  CHECK(got.GetHeader("Date").size() == 29);  // "Tue, 14 Nov 2023 22:13:20 GMT"
  CHECK(got.Body() == "missing");
}

static void url() {
  HUrl u;
  CHECK(u.parse("https://user:pw@example.com:8443/a/b?x=1&y=2#frag"));
  CHECK(u.scheme == "https");
  CHECK(u.username == "user");
  CHECK(u.password == "pw");
  CHECK(u.host == "example.com");
  CHECK(u.port == 8443);
  CHECK(u.path == "/a/b");
  CHECK(u.query == "x=1&y=2");
  CHECK(u.fragment == "frag");
  u.port = 443;
  CHECK(u.dump() == "https://user:pw@example.com/a/b?x=1&y=2#frag");

  CHECK(HUrl::escape("a b&c/d~") == "a%20b%26c%2Fd~");
  CHECK(HUrl::unescape("a%20b+c%2F") == "a b c/");
  CHECK(hv::escapeURL("http://h/p q?a=1") == "http://h/p%20q?a=1");

  hv::QueryParams params;
  CHECK(hv::parse_query_params("?k=v%26w&empty=&z=9", params) == 0);
  CHECK(params.size() == 3);
  CHECK(params["k"] == "v&w");
  CHECK(params["empty"].empty());
  CHECK(params["z"] == "9");
  CHECK(hv::dump_query_params(params) == "empty=&k=v%26w&z=9");
}

static void content() {
  hv::Json j;
  std::string err;
  CHECK(hv::parse_json("{\"a\":[1,2,{\"b\":true}]}", j, err) == 0);
  CHECK(j["a"].size() == 3);
  CHECK(j["a"][2]["b"].get<bool>());
  CHECK(hv::dump_json(j) == "{\"a\":[1,2,{\"b\":true}]}");
  CHECK(hv::parse_json("{\"a\":", j, err) == -1);
  CHECK(!err.empty());

  hv::MultiPart mp;
  mp["user"] = hv::FormData("bob");
  const std::string form = hv::dump_multipart(mp, "XYZ");
  CHECK(form ==
        "--XYZ\r\n"
        "Content-Disposition: form-data; name=\"user\"\r\n"
        "\r\n"
        "bob\r\n"
        "--XYZ--\r\n");
  hv::MultiPart back;
  CHECK(hv::parse_multipart(form, back, "XYZ") == 0);
  CHECK(back.size() == 1);
  CHECK(back["user"].content == "bob");
}

static void strings() {
  hv::StringList parts = hv::split("a,b,,c");
  CHECK(parts.size() == 4);
  CHECK(parts[3] == "c");
  CHECK(hv::trim("  x y \t") == "x y");
  CHECK(hv::replaceAll("a--b-c", "-", "+") == "a++b+c");
  hv::KeyValue kv = hv::splitKV("a=1&b=2");
  CHECK(kv.size() == 2);
  CHECK(kv["b"] == "2");
  CHECK(hv::startswith("libhv", "lib"));
  CHECK(hv::asprintf("%d-%s", 7, "x") == "7-x");

  const unsigned char raw[] = {0xff, 0x00, 0x10};
  CHECK(hv::Base64Encode(raw, 3) == "/wAQ");
  CHECK(hv::Base64Decode("aGVsbG8=") == "hello");
}

static void websocket() {
  char frame[64];
  const char mask[4] = {0x37, (char)0xfa, 0x21, 0x3d};
  // RFC 6455, section 5.7: unmasked and masked "Hello".
  int n = ws_build_frame(frame, "Hello", 5, mask, false);
  CHECK(n == 7);
  CHECK(std::string(frame, n) == std::string("\x81\x05Hello", 7));
  n = ws_build_frame(frame, "Hello", 5, mask, true);
  CHECK(n == 11);
  CHECK(std::string(frame, n) ==
        std::string("\x81\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58", 11));

  WebSocketParser parser;
  int opcode = -1;
  std::string message;
  parser.onMessage = [&](int op, const std::string& msg) {
    opcode = op;
    message = msg;
  };
  CHECK(parser.FeedRecvData(frame, n) == (int)n);
  CHECK(opcode == WS_OPCODE_TEXT);
  CHECK(message == "Hello");
}

int main() {
  http();
  url();
  content();
  strings();
  websocket();
  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  return 0;
}
