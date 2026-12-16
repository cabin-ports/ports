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

  // A ZIP archive written in memory, out of name order, and read back
  // through the sorted (binary search) and the case-sensitive (linear)
  // lookups: these reach the archive helpers miniz.c force-inlines in the
  // GNU dialect (miniz.h:120-128).  The stored entry's CRC-32 is the
  // standard check value of "123456789".
  mz_zip_archive zip;
  std::memset(&zip, 0, sizeof zip);
  if (!mz_zip_writer_init_heap(&zip, 0, 0)) return 7;
  if (!mz_zip_writer_add_mem(&zip, "z/data.bin", src.data(), src.size(), MZ_DEFAULT_LEVEL)) return 8;
  if (!mz_zip_writer_add_mem(&zip, "a/check.txt", "123456789", 9, MZ_NO_COMPRESSION)) return 9;
  void* archive = nullptr;
  size_t archive_size = 0;
  if (!mz_zip_writer_finalize_heap_archive(&zip, &archive, &archive_size)) return 10;
  if (!mz_zip_writer_end(&zip)) return 11;

  std::memset(&zip, 0, sizeof zip);
  if (!mz_zip_reader_init_mem(&zip, archive, archive_size, 0)) return 12;
  if (mz_zip_reader_get_num_files(&zip) != 2) return 13;
  mz_zip_archive_file_stat st;
  if (mz_zip_reader_locate_file(&zip, "a/check.txt", nullptr, 0) != 1) return 14;
  if (!mz_zip_reader_file_stat(&zip, 1, &st)) return 15;
  if (st.m_crc32 != 0xCBF43926u || st.m_uncomp_size != 9 || st.m_method != 0) return 16;
  if (mz_zip_reader_locate_file(&zip, "z/data.bin", nullptr, MZ_ZIP_FLAG_CASE_SENSITIVE) != 0) return 17;
  if (!mz_zip_reader_file_stat(&zip, 0, &st)) return 18;
  if (st.m_method != MZ_DEFLATED || st.m_comp_size >= src.size()) return 19;
  size_t extracted_size = 0;
  void* extracted = mz_zip_reader_extract_file_to_heap(&zip, "z/data.bin", &extracted_size, 0);
  if (!extracted || extracted_size != src.size() || std::memcmp(extracted, src.data(), src.size()) != 0) return 20;
  mz_free(extracted);
  if (mz_zip_reader_locate_file(&zip, "a/missing.txt", nullptr, 0) != -1) return 21;
  if (mz_zip_get_last_error(&zip) != MZ_ZIP_FILE_NOT_FOUND) return 22;
  if (!mz_zip_reader_end(&zip)) return 23;
  mz_free(archive);
  return 0;
}
