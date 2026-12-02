#define FCF_TEST_IMPLEMENTATION
#include <fcfTest/test.hpp>

#include <cstdio>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

static bool ran = false;

FCF_TEST_DEFINE("cabin", "probe", "sum") {
  ran = true;
  std::vector<int> v{1, 2, 3};
  FCF_TEST(std::accumulate(v.begin(), v.end(), 0) == 6, v.size());
}

FCF_TEST_DEFINE("cabin", "fail", "always") {
  FCF_TEST(1 == 2);
}

// Runs only the tests of one group and returns the runner's error flag.
static bool runGroup(const char *group) {
  const char *args[] = {"probe", "--test-group", group};
  bool error = true;
  fcf::NTest::cmdRun(3, args, fcf::NTest::CRM_RUN, &error);
  return error;
}

int main() {
  if (runGroup("probe") || !ran) {
    std::printf("FAIL: passing group did not run cleanly\n");
    return 1;
  }
  if (!runGroup("fail")) {
    std::printf("FAIL: failing group was not reported as an error\n");
    return 1;
  }

  try {
    FCF_TEST(2 + 2 == 5, 4);
  } catch (const std::runtime_error &e) {
    std::string what = e.what();
    if (what.find("Test error: 2 + 2 == 5  [FILE: ") != 0 ||
        what.find("  Values:\n    4: 4\n") == std::string::npos) {
      std::printf("FAIL: unexpected message: %s\n", what.c_str());
      return 1;
    }
    return 0;
  }
  std::printf("FAIL: FCF_TEST(2 + 2 == 5) did not throw\n");
  return 1;
}
