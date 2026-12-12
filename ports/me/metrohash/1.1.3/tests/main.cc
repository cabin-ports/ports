#include <metrohash.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

std::string Hex(const uint8_t* p, size_t n) {
  std::string s;
  char b[3];
  for (size_t i = 0; i < n; ++i) {
    std::snprintf(b, sizeof b, "%02X", p[i]);
    s += b;
  }
  return s;
}

typedef void (*Fn)(const uint8_t*, uint64_t, uint32_t, uint8_t*);

// Upstream's testvector.h: the 63-byte key hashed with seed 0 and seed 1.
bool Check(Fn f, size_t bytes, uint32_t seed, const char* want) {
  const char* key = "012345678901234567890123456789012345678901234567890123456789012";
  uint8_t out[16];
  f(reinterpret_cast<const uint8_t*>(key), 63, seed, out);
  return Hex(out, bytes) == want;
}

}  // namespace

int main() {
  if (!Check(metrohash64_1, 8, 0, "658F044F5C730E40")) return 1;
  if (!Check(metrohash64_1, 8, 1, "AE49EBB0A856537B")) return 2;
  if (!Check(metrohash64_2, 8, 0, "073CAAB960623211")) return 3;
  if (!Check(metrohash64_2, 8, 1, "CF518E9CF58402C0")) return 4;
  if (!Check(metrohash128_1, 16, 0, "ED9997ED9D0A8B0FF3F266399477788F")) return 5;
  if (!Check(metrohash128_1, 16, 1, "DDA6BA67F7DE755EFDF6BEABECCFD1F4")) return 6;
  if (!Check(metrohash128_2, 16, 0, "7BBA6FE119CF35D45507EDF3505359AB")) return 7;
  if (!Check(metrohash128_2, 16, 1, "2DA6AF149A5CDBC12B09DB0846D69EF0")) return 8;

  // The incremental classes agree with their own built-in vectors and with
  // the one-shot hash when the input is split.
  if (!MetroHash64::ImplementationVerified()) return 9;
  if (!MetroHash128::ImplementationVerified()) return 10;
  const uint8_t* key = reinterpret_cast<const uint8_t*>(MetroHash64::test_string);
  uint8_t one[8], inc[8];
  MetroHash64::Hash(key, 63, one, 0);
  MetroHash64 h64(0);
  h64.Update(key, 7);
  h64.Update(key + 7, 56);
  h64.Finalize(inc);
  if (std::memcmp(one, inc, 8) != 0) return 11;
  if (Hex(one, 8) != "6B753DAE06704BAD") return 12;

  uint8_t one128[16], inc128[16];
  MetroHash128::Hash(key, 63, one128, 0);
  MetroHash128 h128(0);
  h128.Update(key, 7);
  h128.Update(key + 7, 56);
  h128.Finalize(inc128);
  if (std::memcmp(one128, inc128, 16) != 0) return 13;
  if (Hex(one128, 16) != "C77CE2BFA4ED9F9B0548B2AC5074A297") return 14;

#if defined(__x86_64__) || defined(_M_X64)
  if (!Check(metrohash128crc_1, 16, 0, "B329ED67831604D3DFAC4E4876D8262F")) return 15;
  if (!Check(metrohash128crc_1, 16, 1, "E8FAB51AF19F18A7B10D0A57D4276DF2")) return 16;
  if (!Check(metrohash128crc_2, 16, 0, "0502A67E257BBD77206BBCA6BBEF2653")) return 17;
  if (!Check(metrohash128crc_2, 16, 1, "2D54F87181A0CF64B02C50D95692BC19")) return 18;
#endif
  return 0;
}
