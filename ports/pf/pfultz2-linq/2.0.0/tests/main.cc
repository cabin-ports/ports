#include <linq.h>

#include <vector>

int main() {
  const std::vector<int> values = {0, 4, -1, 2, 2, -3};
  const auto squares = values | linq::where([](int x) { return x > 0; })
                              | linq::select([](int x) { return x * x; });
  const std::vector<int> result(squares.begin(), squares.end());
  return result == std::vector<int>{16, 4, 4} ? 0 : 1;
}
