// The default build compiles Catch2's own main into the library, so this
// file only defines test cases; a failing one makes that main exit non-zero.
#include <catch_amalgamated.hpp>

#include <stdexcept>
#include <string>
#include <vector>

TEST_CASE("sections and requires", "[basic]") {
  std::vector<int> v{1, 2, 3};
  REQUIRE(v.size() == 3);
  SECTION("push_back") {
    v.push_back(4);
    CHECK(v.size() == 4);
    CHECK(v.back() == 4);
  }
  SECTION("untouched") { CHECK(v.front() == 1); }
}

TEST_CASE("matchers and approx", "[basic]") {
  REQUIRE_THAT(std::string("cabin ports"), Catch::Matchers::StartsWith("cabin"));
  REQUIRE(1.0 / 3.0 == Catch::Approx(0.3333).epsilon(0.001));
  REQUIRE_THROWS_AS(std::vector<int>().at(0), std::out_of_range);
}
