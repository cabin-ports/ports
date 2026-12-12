#include <cstdio>
#include <string>
#include <vector>

#include "commandline.h"

static int failures = 0;

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                  \
    }                                                              \
  } while (0)

int main() {
  // Regular files for stdin (empty) and stdout select the buffered,
  // non-interactive backend on every platform: the Unix check needs both to be
  // terminals, the Windows one either.  Its reader thread sees end of input at
  // once.  Failures go to stderr.
  const std::string in_path = "lionkor-commandline-stdin.txt";
  const std::string out_path = "lionkor-commandline-stdout.txt";
  std::FILE* f = std::fopen(in_path.c_str(), "w");
  CHECK(f != nullptr);
  if (f == nullptr) return 1;
  std::fclose(f);
  CHECK(std::freopen(in_path.c_str(), "r", stdin) != nullptr);
  CHECK(std::freopen(out_path.c_str(), "w", stdout) != nullptr);

  {
    Commandline c("> ");
    CHECK(c.prompt() == "> ");
    c.set_prompt("$ ");
    CHECK(c.prompt() == "$ ");

    std::vector<std::string> written;
    c.on_write = [&](const std::string& s) { written.push_back(s); };
    c.write("hello");
    c.write("world");
    CHECK(written.size() == 2);
    CHECK(written.size() == 2 && written[0] == "hello" && written[1] == "world");

    CHECK(!c.history_enabled());
    c.enable_history();
    CHECK(!c.history_enabled());
    CHECK(c.history_size() == 0);
    CHECK(c.history().empty());
    CHECK(!c.has_command());
  }

  std::fclose(stdin);
  std::fclose(stdout);
  std::remove(in_path.c_str());
  std::remove(out_path.c_str());
  return failures == 0 ? 0 : 1;
}
