#include <fifo_map.hpp>

#include <utility>
#include <vector>

int main() {
  nlohmann::fifo_map<int, int> map{{4, 40}, {2, 20}, {7, 70}};
  using Entries = std::vector<std::pair<int, int>>;
  const auto entries = [&map] { return Entries(map.begin(), map.end()); };
  if (entries() != Entries{{4, 40}, {2, 20}, {7, 70}}) return 1;

  map[4] = 41;
  if (entries() != Entries{{4, 41}, {2, 20}, {7, 70}}) return 2;

  if (map.erase(4) != 1 || entries() != Entries{{2, 20}, {7, 70}}) return 3;

  map[4] = 42;
  if (entries() != Entries{{2, 20}, {7, 70}, {4, 42}}) return 4;
  return 0;
}
