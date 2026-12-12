#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "ulog.h"

static int failures;

#define CHECK(cond)                                                         \
  do {                                                                      \
    if (!(cond)) {                                                          \
      std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
                   #cond);                                                  \
      failures++;                                                           \
    }                                                                       \
  } while (0)

// The default build has a single output, stdout, so read it back from a file.
static std::string read_back(const std::string& path) {
  std::fflush(stdout);
  std::ifstream in(path.c_str());
  std::ostringstream text;
  text << in.rdbuf();
  return text.str();
}

int main() {
  const char* dir = std::getenv("TMPDIR");
  if (dir == nullptr) dir = std::getenv("TEMP");
  const std::string path =
      std::string(dir != nullptr ? dir : "/tmp") + "/microlog-test-cc.txt";

  CHECK(std::string(ulog_level_to_string(ULOG_LEVEL_FATAL)) == "FATAL");
  CHECK(std::string(ulog_level_to_string(ULOG_LEVEL_TOTAL)) == "?");

  CHECK(ulog_output_level_set_all(ULOG_LEVEL_WARN) == ULOG_STATUS_OK);
  ulog_level level = ULOG_LEVEL_FATAL;
  CHECK(ulog_output_level_get(ULOG_OUTPUT_STDOUT, &level) == ULOG_STATUS_OK);
  CHECK(level == ULOG_LEVEL_WARN);

  CHECK(std::freopen(path.c_str(), "w", stdout) != nullptr);
  ulog_info("dropped");
  const int line_warn = __LINE__ + 1;
  ulog_warn("x=%d s=%s", 42, "ok");
  const int line_fatal = __LINE__ + 1;
  ulog_fatal("code %u", 7u);
  const std::string text = read_back(path);
  const std::string file = __FILE__;
  CHECK(text == "WARN  " + file + ":" + std::to_string(line_warn) +
                    ": x=42 s=ok\nFATAL " + file + ":" +
                    std::to_string(line_fatal) + ": code 7\n");

  CHECK(ulog_cleanup() == ULOG_STATUS_OK);
  std::remove(path.c_str());
  return failures == 0 ? 0 : 1;
}
