#include <gul17/cat.h>
#include <gul17/join_split.h>
#include <gul17/ThreadPool.h>
#include <gul17/to_number.h>
#include <gul17/trim.h>
#include <gul17/version.h>

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(x) check((x), __LINE__, #x)

}  // namespace

int main() {
  CHECK(std::string_view(gul17::version) == "26.10.0");

  CHECK(gul17::trim("  hi \t\n") == "hi");

  auto fields = gul17::split("a,b,,c", ",");
  CHECK(fields.size() == 4);
  if (fields.size() == 4) {
    CHECK(fields[0] == "a" && fields[1] == "b" && fields[2].empty() && fields[3] == "c");
  }

  CHECK(gul17::to_number<int>("42") == std::optional<int>{42});
  CHECK(!gul17::to_number<int>("4x").has_value());

  CHECK(gul17::cat("x", 1, '-', 2.5) == "x1-2.500000");

  auto pool = gul17::make_thread_pool(2);
  auto task = pool->add_task([] { return 7; });
  CHECK(task.get_result() == 7);

  return failures == 0 ? 0 : 1;
}
