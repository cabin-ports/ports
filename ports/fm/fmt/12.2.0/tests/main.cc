#include <fmt/format.h>
#include <fmt/ranges.h>

#include <string>
#include <vector>

int main() {
  if (fmt::format("{} has {} ports", "cabin", 3) != "cabin has 3 ports") return 1;
  if (fmt::format("{:>6}|{:<6}|{:^6}", "a", "b", "c") != "     a|b     |  c   ") return 2;
  if (fmt::format("{:08.3f}", 3.14159) != "0003.142") return 3;
  if (fmt::format("{:#x} {:b}", 255, 5) != "0xff 101") return 4;
  if (fmt::format("{1} {0}", "world", "hello") != "hello world") return 5;
  if (fmt::format("{}", fmt::join(std::vector<int>{1, 2, 3}, ", ")) != "1, 2, 3") return 6;
  char buf[16];
  const fmt::format_to_n_result<char*> r = fmt::format_to_n(buf, sizeof buf, "{}", 123456);
  if (r.size != 6 || std::string(buf, 6) != "123456") return 7;
  try {
    (void)fmt::format(fmt::runtime("{:d}"), "str");
    return 8;
  } catch (const fmt::format_error&) {
  }
  return 0;
}
