#include <chrono>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <pqxx/pqxx>

static int failures = 0;

static void check(bool ok, std::string_view what) {
  if (!ok) {
    std::cerr << "failed: " << what << '\n';
    ++failures;
  }
}

template <typename Error, typename Function>
static void refuses(Function function, std::string_view what) {
  try {
    function();
  } catch (const Error &) {
    return;
  }
  check(false, what);
}

int main() {
  check(pqxx::to_string(-42) == "-42", "an integer as text");
  check(pqxx::from_string<double>("2.5") == 2.5, "a double from text");
  check(pqxx::from_string<long double>("-0.125") == -0.125L,
        "a long double from text");
  check(pqxx::from_string<bool>("t"), "a boolean from text");
  refuses<pqxx::conversion_error>([] { (void)pqxx::from_string<int>("12x"); },
                                  "text after an integer");
  refuses<pqxx::conversion_error>(
      [] { (void)pqxx::from_string<short>("70000"); },
      "an integer that does not fit");

  using namespace std::chrono_literals;
  check(pqxx::to_string(std::chrono::year_month_day{2024y / 2 / 29}) ==
            "2024-02-29",
        "a date as text");

  using range = pqxx::range<int>;
  const auto digits = pqxx::from_string<range>("[0,10)");
  check(digits.contains(9) && !digits.contains(10), "a range from text");

  const pqxx::array<std::optional<std::string>> array{
      R"({"a \"quoted\" item",NULL})", pqxx::encoding_group::ascii_safe};
  check(array.size() == 2 && array.at(0) == "a \"quoted\" item" && !array.at(1),
        "an array from text");

  check(pqxx::separated_list(", ", std::vector<int>{1, 2, 3}) == "1, 2, 3",
        "a list as text");
  check(pqxx::params{1, "two", std::nullopt}.size() == 3, "query parameters");

  // libpq rejects the option before it reads the environment or opens a socket.
  try {
    pqxx::connection connection{"host=localhost colour=blue"};
    check(false, "an unknown connection option");
  } catch (const pqxx::broken_connection &error) {
    check(std::string_view{error.what()}.find("colour") !=
              std::string_view::npos,
          "libpq's message in the exception");
  }
  return failures != 0;
}
