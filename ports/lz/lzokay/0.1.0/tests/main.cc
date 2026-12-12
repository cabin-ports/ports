#include <lzokay.hpp>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

static int failures;

#define CHECK(cond)                                           \
  do {                                                        \
    if (!(cond)) {                                            \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                             \
    }                                                         \
  } while (0)

int main() {
  std::string text;
  for (int i = 0; i < 8; ++i) text += "Hello, lzokay! ";
  text += "0123456789";
  const auto* src = reinterpret_cast<const uint8_t*>(text.data());

  const uint8_t expected[] = {
      0x20, 0x48, 0x65, 0x6c, 0x6c, 0x6f, 0x2c, 0x20, 0x6c, 0x7a, 0x6f,
      0x6b, 0x61, 0x79, 0x21, 0x20, 0x20, 0x48, 0x38, 0x00, 0x07, 0x30,
      0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x11, 0x00,
      0x00};

  std::vector<uint8_t> packed(lzokay::compress_worst_size(text.size()));
  std::size_t packed_size = 0;
  lzokay::Dict<> dict;
  CHECK(lzokay::compress(src, text.size(), packed.data(), packed.size(),
                         packed_size, dict) == lzokay::EResult::Success);
  CHECK(packed_size == sizeof expected);
  CHECK(std::memcmp(packed.data(), expected, sizeof expected) == 0);

  // The dictionary is reusable and the overload without one agrees.
  std::vector<uint8_t> again(packed.size());
  std::size_t again_size = 0;
  CHECK(lzokay::compress(src, text.size(), again.data(), again.size(),
                         again_size) == lzokay::EResult::Success);
  CHECK(again_size == packed_size &&
        std::memcmp(again.data(), packed.data(), packed_size) == 0);

  std::vector<uint8_t> out(text.size());
  std::size_t out_size = 0;
  CHECK(lzokay::decompress(packed.data(), packed_size, out.data(), out.size(),
                           out_size) == lzokay::EResult::Success);
  CHECK(out_size == text.size());
  CHECK(std::memcmp(out.data(), text.data(), text.size()) == 0);

  // A truncated stream is an input overrun, and a short output buffer an
  // output overrun.
  CHECK(lzokay::decompress(packed.data(), packed_size - 1, out.data(),
                           out.size(), out_size) ==
        lzokay::EResult::InputOverrun);
  CHECK(lzokay::decompress(packed.data(), packed_size, out.data(),
                           out.size() - 1, out_size) ==
        lzokay::EResult::OutputOverrun);
  std::vector<uint8_t> tiny(4);
  CHECK(lzokay::compress(src, text.size(), tiny.data(), tiny.size(),
                         out_size) == lzokay::EResult::OutputOverrun);

  if (failures == 0) std::puts("ok");
  return failures != 0;
}
