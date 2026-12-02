#include <inflatelib.hpp>

#include <array>
#include <cstdio>
#include <cstring>
#include <stdexcept>

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                          \
    }                                                                    \
  } while (0)

static constexpr std::array<std::byte, 7> fixed_hello = {
    std::byte{0xcb}, std::byte{0x48}, std::byte{0xcd}, std::byte{0xc9},
    std::byte{0xc9}, std::byte{0x07}, std::byte{0x00}};
static constexpr std::array<std::byte, 1> bad_block = {std::byte{0x07}};

int main() {
  inflatelib::stream s;
  CHECK(static_cast<bool>(s));

  std::array<std::byte, 16> out{};
  std::span<const std::byte> in{fixed_hello};
  std::span<std::byte> o{out};
  CHECK(!s.inflate(in, o));  // false: the stream reached EOF
  CHECK(in.empty() && o.size() == out.size() - 5);
  CHECK(std::memcmp(out.data(), "hello", 5) == 0);
  CHECK(s.get()->total_in == 7 && s.get()->total_out == 5);

  s.reset();
  out.fill(std::byte{0});
  in = fixed_hello;
  o = out;
  CHECK(!s.inflate64(in, o));
  CHECK(std::memcmp(out.data(), "hello", 5) == 0);

  s.reset();
  in = bad_block;
  o = out;
  bool threw = false;
  try {
    (void)s.inflate(in, o);
  } catch (const std::runtime_error& e) {
    threw = e.what()[0] != '\0';
  }
  CHECK(threw);
  return 0;
}
