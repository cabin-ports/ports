#include <obfuscate.h>

#include <cstdio>
#include <cstring>
#include <cwchar>

static int failures = 0;

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                  \
    }                                                              \
  } while (0)

int main() {
  constexpr ay::key_type k0 = ay::generate_key(0);
  constexpr ay::key_type k1 = ay::generate_key(1);
  static_assert(k0 == 0x0101010101010101ull, "key of seed 0");
  CHECK(k1 == 0xb557bdfd35c3cb2dull);
  CHECK(ay::generate_key(42) == 0x810979618f4359cdull);

  // The XOR cipher toggles bytes in place.
  char buf[3] = {'a', 'b', 'c'};
  ay::cipher(buf, 3, k0);
  CHECK(buf[0] == '`' && buf[1] == 'c' && buf[2] == 'b');
  ay::cipher(buf, 3, k0);
  CHECK(std::memcmp(buf, "abc", 3) == 0);

  // Compile-time obfuscation, and a different key gives different bytes.
  constexpr auto o0 = ay::make_obfuscator<4, 0x0101010101010101ull>("abc");
  constexpr auto o1 = ay::make_obfuscator<4, 0x0202020202020202ull>("abc");
  CHECK(o0.size() == 4);
  CHECK(o0.data()[0] == '`' && o0.data()[1] == 'c' && o0.data()[2] == 'b');
  CHECK(o0.data()[3] == '\x01');
  CHECK(o1.data()[0] == 'c' && o1.data()[3] == '\x02');
  CHECK(o0.key() != o1.key());

  // Runtime decrypt and re-encrypt.
  auto& s = AY_OBFUSCATE("Hello World");
  CHECK(s.is_encrypted());
  const char* p = s;
  CHECK(std::strcmp(p, "Hello World") == 0);
  CHECK(!s.is_encrypted());
  s.encrypt();
  CHECK(s.is_encrypted());
  s.decrypt();
  CHECK(!s.is_encrypted());
  CHECK(std::strcmp(s, "Hello World") == 0);

  // Explicit keys, wide strings.
  auto& a = AY_OBFUSCATE_KEY("secret", 0x0101010101010101ull);
  auto& b = AY_OBFUSCATE_KEY("secret", 0x0202020202020202ull);
  CHECK(std::strcmp(a, "secret") == 0);
  CHECK(std::strcmp(b, "secret") == 0);
  auto& w = AY_OBFUSCATE_KEY(L"wide", 0x0101010101010101ull);
  CHECK(std::wcscmp(static_cast<const wchar_t*>(w), L"wide") == 0);

  return failures == 0 ? 0 : 1;
}
