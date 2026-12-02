#include <compare>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <flat_map.hpp>
#include <flat_multiset.hpp>
#include <flat_set.hpp>

static int failures = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::cerr << "FAIL: " #cond " (line " << __LINE__ << ")\n";            \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

int main() {
  fc::vector_map<std::string, int> m;
  m["b"] = 2;
  m["a"] = 1;
  m.insert({"c", 3});
  CHECK(m.size() == 3);
  CHECK(m.begin()->first == "a");
  CHECK(m.has("b") != nullptr && *m.has("b") == 2);
  CHECK(m.has("z") == nullptr);
  CHECK(m.at("c") == 3);
  bool thrown = false;
  try {
    m.at("z");
  } catch (const std::out_of_range &) {
    thrown = true;
  }
  CHECK(thrown);
  CHECK(m.erase("b") == 1);
  CHECK(m.count("b") == 0);
  CHECK(m.size() == 2);

  fc::vector_set<int> s{5, 1, 3, 1};
  CHECK(s.size() == 3);
  CHECK((s.container == std::vector<int>{1, 3, 5}));

  fc::vector_multiset<int> ms{2, 1, 2};
  CHECK(ms.size() == 3);
  CHECK(ms.count(2) == 2);

  CHECK((fc::vector_set<int>{1, 2} <=> fc::vector_set<int>{1, 3}) < 0);
  CHECK((fc::vector_set<int>{1, 3} <=> fc::vector_set<int>{1, 2}) > 0);

  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
