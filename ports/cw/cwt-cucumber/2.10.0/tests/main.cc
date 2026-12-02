#include "cucumber.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

int counter = 0;
int calls = 0;
int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

std::string write_feature(const char *name, std::string_view text) {
  const std::filesystem::path path = std::filesystem::temp_directory_path() / name;
  std::ofstream(path) << text;
  return path.string();
}

cuke::results::test_status run(std::vector<std::string> args) {
  cuke::results::test_results().clear();
  std::vector<const char *> argv{"cwt-cucumber-probe"};
  for (const std::string &arg : args) {
    argv.push_back(arg.c_str());
  }
  return cuke::entry_point(static_cast<int>(argv.size()), argv.data());
}

using cuke::results::test_status;

}  // namespace

GIVEN(given_counter, "a counter at {int}") {
  const int start = CUKE_ARG(1);
  counter = start;
  ++calls;
}

WHEN(when_add, "I add {int}") {
  const int n = CUKE_ARG(1);
  counter += n;
  ++calls;
}

THEN(then_counter, "the counter is {int}") {
  const int expected = CUKE_ARG(1);
  ++calls;
  cuke::equal(counter, expected);
}

int main() {
  check(cuke::version::as_string() == "2.10", "version string");

  const std::string counter_feature = write_feature("cwt-cucumber-probe-counter.feature",
                                                    "Feature: Counter\n"
                                                    "\n"
                                                    "  Scenario: adds\n"
                                                    "    Given a counter at 2\n"
                                                    "    When I add 3\n"
                                                    "    Then the counter is 5\n"
                                                    "\n"
                                                    "  Scenario: wrong sum\n"
                                                    "    Given a counter at 1\n"
                                                    "    When I add 1\n"
                                                    "    Then the counter is 3\n");
  const std::string undefined_feature = write_feature("cwt-cucumber-probe-undefined.feature",
                                                      "Feature: Undefined\n"
                                                      "\n"
                                                      "  Scenario: multiplies\n"
                                                      "    Given a counter at 2\n"
                                                      "    When I multiply by 2\n"
                                                      "    Then the counter is 4\n");

  // One passing and one failing scenario.
  check(run({counter_feature}) == test_status::failed, "counter run fails");
  const auto &results = cuke::results::test_results();
  check(calls == 6, "every step body ran");
  check(counter == 2, "the second scenario left the counter at 2");
  check(results.scenarios_passed() == 1 && results.scenarios_failed() == 1, "scenario counts");
  check(results.steps_passed() == 5 && results.steps_failed() == 1, "step counts");
  auto &data = cuke::results::test_results().data();
  check(data.size() == 1 && data[0].name == "Counter" && data[0].scenarios.size() == 2,
        "one feature with two scenarios");
  if (data.size() == 1 && data[0].scenarios.size() == 2) {
    const auto &adds = data[0].scenarios[0];
    const auto &wrong = data[0].scenarios[1];
    check(adds.name == "adds" && adds.status == test_status::passed, "first scenario passed");
    check(wrong.name == "wrong sum" && wrong.status == test_status::failed,
          "second scenario failed");
    check(wrong.steps.size() == 3 && wrong.steps[2].status == test_status::failed &&
              wrong.steps[1].status == test_status::passed,
          "the Then step failed");
  }

  // An undefined step fails the run and skips the steps after it.
  calls = 0;
  check(run({undefined_feature}) == test_status::failed, "undefined run fails");
  check(calls == 1, "only the step before the undefined one ran");
  check(results.steps_passed() == 1 && results.steps_undefined() == 1 &&
            results.steps_skipped() == 1,
        "undefined step counts");

  // A dry run invokes no step and skips every scenario; with
  // UNDEFINED_STEPS_ARE_A_FAILURE a skipped scenario with an undefined step
  // still fails.
  calls = 0;
  check(run({counter_feature, "--dry-run"}) == test_status::passed, "dry run of defined steps passes");
  check(results.scenarios_skipped() == 2 && results.scenarios_failed() == 0,
        "dry run skips both scenarios");
  check(run({undefined_feature, "--dry-run"}) == test_status::failed,
        "dry run with an undefined step fails");
  check(results.scenarios_failed() == 1 && results.steps_undefined() == 1,
        "dry run counts the undefined step");
  check(calls == 0, "a dry run invokes no step");

  std::filesystem::remove(counter_feature);
  std::filesystem::remove(undefined_feature);
  if (failures != 0) {
    return EXIT_FAILURE;
  }
  std::puts("cwt-cucumber probe: ok");
  return EXIT_SUCCESS;
}
