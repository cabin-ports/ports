#include <sfl/flat_map.hpp>
#include <sfl/small_unordered_map.hpp>
#include <sfl/small_vector.hpp>
#include <sfl/static_vector.hpp>

#include <cstdlib>
#include <iostream>
#include <string>

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::cerr << __FILE__ << ":" << __LINE__ << ": " #cond << std::endl; \
      return EXIT_FAILURE;                                                 \
    }                                                                      \
  } while (0)

int main() {
  // small_vector: inline storage up to 4, then heap growth keeping order.
  sfl::small_vector<int, 4> sv;
  for (int i = 0; i < 4; ++i) sv.push_back(i * 10);
  CHECK(sv.size() == 4 && sv.capacity() == 4);
  for (int i = 4; i < 10; ++i) sv.push_back(i * 10);
  CHECK(sv.size() == 10 && sv.capacity() > 4);
  for (int i = 0; i < 10; ++i) CHECK(sv[i] == i * 10);
  sv.erase(sv.begin() + 1);
  CHECK(sv.size() == 9 && sv[1] == 20 && sv.back() == 90);

  // static_vector: fixed capacity, no allocation.
  sfl::static_vector<int, 3> st;
  CHECK(st.capacity() == 3 && st.empty());
  st.emplace_back(7);
  st.emplace_back(8);
  st.emplace_back(9);
  CHECK(st.size() == 3 && st.capacity() == 3);
  CHECK(st.front() == 7 && st.back() == 9);

  // flat_map: sorted by key regardless of insertion order.
  sfl::flat_map<int, std::string> fm;
  fm.emplace(30, "thirty");
  fm.emplace(10, "ten");
  fm.emplace(20, "twenty");
  CHECK(!fm.emplace(20, "again").second);
  CHECK(fm.size() == 3);
  int expected = 10;
  for (const auto& kv : fm) {
    CHECK(kv.first == expected);
    expected += 10;
  }
  CHECK(fm.find(20) != fm.end() && fm.find(20)->second == "twenty");
  CHECK(fm.find(25) == fm.end());
  CHECK(fm.erase(10) == 1 && fm.size() == 2 && fm.begin()->first == 20);

  // small_unordered_map: string keys, more elements than the inline capacity.
  sfl::small_unordered_map<std::string, int, 2> um;
  const char* keys[] = {"a", "bb", "ccc", "dddd", "eeeee"};
  for (int i = 0; i < 5; ++i) um.emplace(keys[i], i + 1);
  CHECK(um.size() == 5);
  for (int i = 0; i < 5; ++i) {
    auto it = um.find(keys[i]);
    CHECK(it != um.end() && it->second == i + 1);
  }
  CHECK(um.find("missing") == um.end());
  CHECK(um.erase("ccc") == 1 && um.size() == 4 && um.count("ccc") == 0);
  return EXIT_SUCCESS;
}
