#include <miniz.h>

#include <cstring>
#include <vector>

int main() {
  if (mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>("123456789"), 9) != 0xCBF43926u) return 1;

  std::vector<unsigned char> src(4096);
  for (size_t i = 0; i < src.size(); ++i) src[i] = static_cast<unsigned char>((i * 7) % 13);

  mz_ulong packed_len = mz_compressBound(static_cast<mz_ulong>(src.size()));
  std::vector<unsigned char> packed(packed_len);
  if (mz_compress(packed.data(), &packed_len, src.data(), static_cast<mz_ulong>(src.size())) != MZ_OK) return 2;
  if (packed_len >= src.size()) return 3;

  std::vector<unsigned char> out(src.size());
  mz_ulong out_len = static_cast<mz_ulong>(out.size());
  if (mz_uncompress(out.data(), &out_len, packed.data(), packed_len) != MZ_OK) return 4;
  if (out_len != src.size() || std::memcmp(out.data(), src.data(), src.size()) != 0) return 5;

  packed[packed_len / 2] ^= 0xFF;
  out_len = static_cast<mz_ulong>(out.size());
  if (mz_uncompress(out.data(), &out_len, packed.data(), packed_len) == MZ_OK) return 6;
  return 0;
}
