#include <LUrlParser.h>

#include <cstdio>

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::fprintf(stderr, "FAILED: %s (line %d)\n", #cond, __LINE__); \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

int main() {
  using LUrlParser::ParseURL;

  auto u = ParseURL::parseURL(
      "HTTPS://user:secret@example.com:8080/a/b.html?x=1&y=2#frag");
  CHECK(u.isValid());
  CHECK(u.errorCode_ == LUrlParser::LUrlParserError_Ok);
  CHECK(u.scheme_ == "https");
  CHECK(u.userName_ == "user");
  CHECK(u.password_ == "secret");
  CHECK(u.host_ == "example.com");
  CHECK(u.port_ == "8080");
  CHECK(u.path_ == "a/b.html");
  CHECK(u.query_ == "x=1&y=2");
  CHECK(u.fragment_ == "frag");
  int port = 0;
  CHECK(u.getPort(&port) && port == 8080);

  auto v = ParseURL::parseURL("ftp://[::1]:21/pub");
  CHECK(v.isValid());
  CHECK(v.scheme_ == "ftp");
  CHECK(v.host_ == "[::1]");
  CHECK(v.port_ == "21");
  CHECK(v.path_ == "pub");
  CHECK(v.userName_.empty() && v.query_.empty() && v.fragment_.empty());

  auto w = ParseURL::parseURL("http://example.com");
  CHECK(w.isValid());
  CHECK(w.host_ == "example.com");
  CHECK(w.port_.empty() && w.path_.empty());
  CHECK(!w.getPort(&port));

  CHECK(ParseURL::parseURL("http://h:70000/").getPort(&port) == false);

  CHECK(ParseURL::parseURL("example.com").errorCode_ ==
        LUrlParser::LUrlParserError_NoUrlCharacter);
  CHECK(ParseURL::parseURL("ht tp://x").errorCode_ ==
        LUrlParser::LUrlParserError_InvalidSchemeName);
  CHECK(ParseURL::parseURL("http:/x").errorCode_ ==
        LUrlParser::LUrlParserError_NoDoubleSlash);
  CHECK(ParseURL::parseURL("http://[::1]x").errorCode_ ==
        LUrlParser::LUrlParserError_NoSlash);
  CHECK(!ParseURL::parseURL("nope").isValid());

  return failures == 0 ? 0 : 1;
}
