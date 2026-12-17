#include <parsi/parsi.hpp>

#include <string_view>

int main() {
  const auto hex = parsi::expect(parsi::Charset("0123456789abcdefABCDEF"));
  const auto byte = parsi::repeat<2, 2>(hex);
  std::string_view first, second;
  const auto parse = parsi::sequence(
      parsi::extract(byte, [&](std::string_view s) { first = s; }),
      parsi::expect(':'),
      parsi::extract(byte, [&](std::string_view s) { second = s; }),
      parsi::eos());

  if (!parse("A0:1c") || first != "A0" || second != "1c") return 1;
  if (parse("A0-1c")) return 2;
  if (parse("A0:1g")) return 3;
  if (parse("A0:1")) return 4;
  if (parse("A0:1cc")) return 5;
  if (parse("A0:1c!")) return 6;
  return 0;
}
