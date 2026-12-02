// Links cucumber-no-main alone and reads back the JSON report and steps
// catalog, which the library writes with nlohmann/json (WITH_JSON).
#include "cucumber.hpp"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

int total = 0;
int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    ++failures;
  }
}

std::string temp_path(const char *name) {
  return (std::filesystem::temp_directory_path() / name).string();
}

cuke::results::test_status run(std::vector<std::string> args) {
  std::vector<const char *> argv{"no-main"};
  for (const std::string &arg : args) {
    argv.push_back(arg.c_str());
  }
  return cuke::entry_point(static_cast<int>(argv.size()), argv.data());
}

nlohmann::json read_json(const std::string &path) {
  std::ifstream in(path);
  return nlohmann::json::parse(in, nullptr, false);
}

}  // namespace

GIVEN(given_total, "a total of {int}") {
  const int start = CUKE_ARG(1);
  total = start;
}

WHEN(when_add, "{int} is added") {
  const int n = CUKE_ARG(1);
  total += n;
}

THEN(then_total, "the total is {int}") {
  const int expected = CUKE_ARG(1);
  cuke::equal(total, expected);
}

int main() {
  const std::string feature = temp_path("cwt-cucumber-no-main.feature");
  const std::string report = temp_path("cwt-cucumber-no-main-report.json");
  const std::string catalog = temp_path("cwt-cucumber-no-main-catalog.json");
  std::ofstream(feature) << "Feature: Totals\n"
                            "\n"
                            "  Scenario: sum\n"
                            "    Given a total of 4\n"
                            "    When 6 is added\n"
                            "    Then the total is 10\n"
                            "\n"
                            "  Scenario: bad sum\n"
                            "    Given a total of 4\n"
                            "    When 6 is added\n"
                            "    Then the total is 11\n";

  check(run({feature, "--report-json", report}) == cuke::results::test_status::failed,
        "report run fails on the bad sum");
  const nlohmann::json features = read_json(report);
  check(features.is_array() && features.size() == 1, "report holds one feature");
  if (features.is_array() && features.size() == 1) {
    const nlohmann::json &f = features[0];
    check(f.value("name", "") == "Totals" && f.value("keyword", "") == "Feature",
          "feature name and keyword");
    check(f.value("uri", "") == feature, "feature uri");
    const nlohmann::json &elements = f["elements"];
    check(elements.is_array() && elements.size() == 2, "two scenarios");
    if (elements.is_array() && elements.size() == 2) {
      check(elements[0].value("name", "") == "sum" && elements[1].value("name", "") == "bad sum",
            "scenario names");
      for (const nlohmann::json &step : elements[0]["steps"]) {
        check(step["result"].value("status", "") == "passed", "sum steps passed");
      }
      const nlohmann::json &bad = elements[1]["steps"];
      check(bad.size() == 3 && bad[2].value("name", "") == "the total is 11" &&
                bad[2]["result"].value("status", "") == "failed" &&
                bad[2]["result"].contains("error_message") && bad[2].value("line", 0) == 11,
            "failed step and its line");
    }
  }

  check(run({"--steps-catalog-json", catalog}) == cuke::results::test_status::passed,
        "catalog export");
  const nlohmann::json steps = read_json(catalog);
  check(steps.is_object() && steps["steps_catalog"].size() == 3, "catalog holds three steps");
  if (steps.is_object() && steps["steps_catalog"].size() == 3) {
    int found = 0;
    for (const nlohmann::json &step : steps["steps_catalog"]) {
      const std::string function = step.value("function", "");
      const std::string definition = step.value("definition", "");
      const std::string type = step.value("type", "");
      check(step["var_types"] == nlohmann::json::array({"int"}), "var_types");
      found += (function == "given_total" && definition == "a total of {int}" && type == "Given") +
               (function == "when_add" && definition == "{int} is added" && type == "When") +
               (function == "then_total" && definition == "the total is {int}" && type == "Then");
    }
    check(found == 3, "catalog entries");
  }

  std::filesystem::remove(feature);
  std::filesystem::remove(report);
  std::filesystem::remove(catalog);
  if (failures != 0) {
    return EXIT_FAILURE;
  }
  std::puts("cwt-cucumber no-main probe: ok");
  return EXIT_SUCCESS;
}
