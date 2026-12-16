// Consumer test from C++: the C API through pcre.h's extern "C" block, a
// global-match loop with pcre_fullinfo, the POSIX wrapper, and pcrecpp.
#include <pcre.h>
#include <pcre_scanner.h>
#include <pcrecpp.h>
#include <pcreposix.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what, int line) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

std::vector<std::string> find_all(const char* pattern, const std::string& text) {
  std::vector<std::string> found;
  const char* error = 0;
  int offset = -1;
  pcre* re = pcre_compile(pattern, PCRE_UTF8, &error, &offset, 0);
  if (re == 0) {
    std::fprintf(stderr, "pcre_compile failed at %d: %s\n", offset, error);
    ++failures;
    return found;
  }
  int captures = -1;
  CHECK(pcre_fullinfo(re, 0, PCRE_INFO_CAPTURECOUNT, &captures) == 0);
  CHECK(captures == 1);
  int ovector[6];
  int start = 0;
  while (start <= static_cast<int>(text.size()) &&
         pcre_exec(re, 0, text.data(), static_cast<int>(text.size()), start, 0,
                   ovector, 6) == 2) {
    found.push_back(text.substr(ovector[2], ovector[3] - ovector[2]));
    start = ovector[1] > ovector[0] ? ovector[1] : ovector[1] + 1;
  }
  pcre_free(re);
  return found;
}

// pcrecpp: typed captures (long long and unsigned long long included),
// replacement, extraction, consuming a StringPiece, and a Scanner pass.
void test_pcrecpp() {
  std::string word;
  int number = 0;
  CHECK(pcrecpp::RE("(\\w+):(\\d+)").FullMatch("ruby:1234", &word, &number));
  CHECK(word == "ruby" && number == 1234);
  CHECK(!pcrecpp::RE("(\\w+):(\\d+)").FullMatch("ruby:1234x", &word, &number));
  CHECK(pcrecpp::RE("(\\d+)").PartialMatch("x = 42;", &number));
  CHECK(number == 42);

  long long big = 0;
  CHECK(pcrecpp::RE("(-?\\d+)").FullMatch("-9000000000", &big));
  CHECK(big == -9000000000LL);
  unsigned long long ubig = 0;
  CHECK(pcrecpp::RE("(\\d+)").FullMatch("18446744073709551615", &ubig));
  CHECK(ubig == 18446744073709551615ULL);
  CHECK(pcrecpp::RE("([0-9a-f]+)").FullMatch("7fffffffffffffff",
                                             pcrecpp::Hex(&big)));
  CHECK(big == 9223372036854775807LL);
  // One past LLONG_MAX does not fit: the capture is rejected.
  CHECK(!pcrecpp::RE("(\\d+)").FullMatch("9223372036854775808", &big));

  std::string text = "yabba dabba doo";
  CHECK(pcrecpp::RE("b+").Replace("d", &text));
  CHECK(text == "yada dabba doo");
  text = "yabba dabba doo";
  CHECK(pcrecpp::RE("b+").GlobalReplace("d", &text) == 2);
  CHECK(text == "yada dada doo");
  std::string out;
  CHECK(pcrecpp::RE("(.*)@([^.]*)").Extract("\\2!\\1", "kremvax@ussr.com", &out));
  CHECK(out == "ussr!kremvax");
  CHECK(pcrecpp::RE::QuoteMeta("1.5-2.0?") == "1\\.5\\-2\\.0\\?");
  CHECK(!pcrecpp::RE("a(b").error().empty());

  pcrecpp::StringPiece input("a1 b22 c333");
  pcrecpp::RE digits("(\\d+)");
  int sum = 0;
  while (digits.FindAndConsume(&input, &number)) sum += number;
  CHECK(sum == 356);

  pcrecpp::Scanner scanner("alpha = 1,\nbeta = 22");
  scanner.SetSkipExpression("\\s+|,");
  pcrecpp::RE pair("(\\w+) = (\\d+)");
  std::vector<std::string> keys;
  int total = 0;
  while (scanner.Consume(pair, &word, &number)) {
    keys.push_back(word);
    total += number;
  }
  CHECK(keys.size() == 2 && keys[0] == "alpha" && keys[1] == "beta");
  CHECK(total == 23);
  CHECK(scanner.LineNumber() == 2);
}

}  // namespace

int main() {
  std::vector<std::string> keys =
      find_all("(\\w+)=", "alpha=1, beta=22; gamma=333");
  CHECK(keys.size() == 3);
  CHECK(keys.size() == 3 && keys[0] == "alpha" && keys[1] == "beta" &&
        keys[2] == "gamma");

  // Empty matches advance one position at a time.
  CHECK(find_all("(x*)", "ab").size() == 3);

  regex_t re;
  regmatch_t match[2];
  CHECK(regcomp(&re, "(\\d+)$", 0) == 0);
  CHECK(regexec(&re, "order 1234", 2, match, 0) == 0);
  CHECK(match[1].rm_so == 6 && match[1].rm_eo == 10);
  regfree(&re);

  test_pcrecpp();

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("pcre C++ consumer test passed");
  return 0;
}
