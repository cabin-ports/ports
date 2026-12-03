#include <librsync.h>

#include <cstdio>
#include <cstring>

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c);   \
      return 1;                                                               \
    }                                                                         \
  } while (0)

struct basis_t {
  const char *data;
  std::size_t len;
};

/* Runs a job over one whole input buffer into out, which must be big enough. */
static rs_result run(rs_job_t *job, const void *in, std::size_t in_len, char *out,
                     std::size_t out_cap, std::size_t *out_len) {
  rs_buffers_t buf;
  rs_result r;
  buf.next_in = const_cast<char *>(static_cast<const char *>(in));
  buf.avail_in = in_len;
  buf.eof_in = 1;
  buf.next_out = out;
  buf.avail_out = out_cap;
  r = rs_job_iter(job, &buf);
  *out_len = out_cap - buf.avail_out;
  rs_job_free(job);
  return r;
}

static rs_result read_basis(void *opaque, rs_long_t pos, std::size_t *len,
                            void **buf) {
  const basis_t *b = static_cast<const basis_t *>(opaque);
  if (pos < 0 || static_cast<std::size_t>(pos) > b->len) return RS_INPUT_ENDED;
  if (*len > b->len - static_cast<std::size_t>(pos)) *len = b->len - static_cast<std::size_t>(pos);
  std::memcpy(*buf, b->data + pos, *len);
  return RS_DONE;
}

int main() {
  static const unsigned char abc_md4[16] = {0xa4, 0x48, 0x01, 0x7a, 0xaf, 0x21,
                                            0xd8, 0x52, 0x5f, 0xc1, 0x0a, 0xe8,
                                            0x7a, 0xa6, 0x72, 0x9d};
  /* BLAKE2b-256 of "abc". */
  static const unsigned char abc_b2[8] = {0xbd, 0xdd, 0x81, 0x3c,
                                          0x63, 0x42, 0x39, 0x72};
  unsigned char md4[16];
  char old_data[200], new_data[210], sig[512], delta[512], patched[512];
  std::size_t sig_len, delta_len, patched_len, i;
  rs_signature_t *loaded = NULL;
  rs_job_t *job;
  basis_t basis;
  char bad[8] = {'r', 's', 0x02, 0x37, 0, 0, 0, 0};

  CHECK(std::strcmp(rs_librsync_version, "librsync 2.3.4") == 0);
  CHECK(std::strcmp(rs_strerror(RS_DONE), "OK") == 0);

  rs_mdfour(md4, "abc", 3);
  CHECK(std::memcmp(md4, abc_md4, 16) == 0);

  /* A signature of "abc" with a BLAKE2 strong sum: 12 header bytes, then one
     block's 4-byte weak sum and 8-byte strong sum, the start of BLAKE2b-256. */
  job = rs_sig_begin(16, 8, RS_BLAKE2_SIG_MAGIC);
  CHECK(job != NULL);
  CHECK(run(job, "abc", 3, sig, sizeof sig, &sig_len) == RS_DONE);
  CHECK(sig_len == 24);
  CHECK(std::memcmp(sig, "rs\x01\x37\0\0\0\x10\0\0\0\x08", 12) == 0);
  CHECK(std::memcmp(sig + 16, abc_b2, 8) == 0);

  for (i = 0; i < sizeof old_data; i++) old_data[i] = static_cast<char>(i * 7 + i / 13);
  std::memcpy(new_data, old_data, 100);
  std::memcpy(new_data + 100, "0123456789", 10);
  std::memcpy(new_data + 110, old_data + 100, 100);

  /* 200 bytes in 16-byte blocks: 13 blocks of 4 + 8 bytes after the header. */
  job = rs_sig_begin(16, 8, RS_RK_BLAKE2_SIG_MAGIC);
  CHECK(job != NULL);
  CHECK(run(job, old_data, sizeof old_data, sig, sizeof sig, &sig_len) ==
        RS_DONE);
  CHECK(sig_len == 12 + 13 * 12);
  CHECK(std::memcmp(sig, "rs\x01G", 4) == 0);

  job = rs_loadsig_begin(&loaded);
  CHECK(job != NULL);
  CHECK(run(job, sig, sig_len, delta, sizeof delta, &delta_len) == RS_DONE);
  CHECK(rs_build_hash_table(loaded) == RS_DONE);

  job = rs_delta_begin(loaded);
  CHECK(job != NULL);
  CHECK(run(job, new_data, sizeof new_data, delta, sizeof delta, &delta_len) ==
        RS_DONE);
  rs_free_sumset(loaded);
  CHECK(std::memcmp(delta, "rs\x02\x36", 4) == 0);
  CHECK(delta_len < sizeof new_data);

  basis.data = old_data;
  basis.len = sizeof old_data;
  job = rs_patch_begin(read_basis, &basis);
  CHECK(job != NULL);
  CHECK(run(job, delta, delta_len, patched, sizeof patched, &patched_len) ==
        RS_DONE);
  CHECK(patched_len == sizeof new_data);
  CHECK(std::memcmp(patched, new_data, sizeof new_data) == 0);

  /* A stream that does not start with the delta magic is rejected. */
  job = rs_patch_begin(read_basis, &basis);
  CHECK(job != NULL);
  CHECK(run(job, bad, sizeof bad, patched, sizeof patched, &patched_len) ==
        RS_BAD_MAGIC);
  CHECK(std::strcmp(rs_strerror(RS_BAD_MAGIC),
               "bad magic number at start of stream") == 0);
  return 0;
}
