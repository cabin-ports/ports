#include <ethash/ethash.h>
#include <ethash/global_context.h>
#include <ethash/keccak.h>

#include <stdio.h>
#include <string.h>

static int fail(const char *what) {
  fprintf(stderr, "ethash: %s\n", what);
  return 1;
}

static unsigned nibble(char c) {
  return c <= '9' ? (unsigned)(c - '0') : (unsigned)(c - 'a' + 10);
}

static union ethash_hash256 from_hex(const char *hex) {
  union ethash_hash256 h;
  size_t i;
  for (i = 0; i < 32; ++i)
    h.bytes[i] = (uint8_t)(nibble(hex[2 * i]) << 4 | nibble(hex[2 * i + 1]));
  return h;
}

static int equal(const union ethash_hash256 *a, const char *hex) {
  const union ethash_hash256 b = from_hex(hex);
  return memcmp(a->bytes, b.bytes, sizeof b.bytes) == 0;
}

int main(void) {
  /* Block 0 of upstream's test/unittests/test_cases.hpp. */
  const union ethash_hash256 header = from_hex(
      "2a8de2adf89af77358250bf908bf04ba94a6e8c3ba87775564a41d269a05e4ce");
  const uint64_t nonce = 0x4242424242424242;
  const char *mix_hex =
      "58f759ede17a706c93f13030328bcea40c1d1341fb26f2facd21ceb0dae57017";
  const char *final_hex =
      "dd47fd2d98db51078356852d7c4014e6a5d6c387c35f40e2875b74a256ed7906";
  union ethash_hash256 h, boundary;
  struct ethash_epoch_context *ctx;
  const struct ethash_epoch_context *global;
  struct ethash_result r;

  h = ethash_keccak256((const uint8_t *)"", 0);
  if (!equal(&h, "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470"))
    return fail("keccak256 of the empty string");

  if (ethash_calculate_light_cache_num_items(0) != 262139 ||
      ethash_calculate_full_dataset_num_items(0) != 8388593)
    return fail("epoch 0 sizes");

  h = ethash_calculate_epoch_seed(1);
  if (!equal(&h, "290decd9548b62a8d60345a988386fc84ba6bc95484008f6362f93160ef3e563"))
    return fail("epoch 1 seed");

  ctx = ethash_create_epoch_context(0);
  if (ctx == NULL || ctx->epoch_number != 0 ||
      ctx->light_cache_num_items != 262139 ||
      ctx->full_dataset_num_items != 8388593)
    return fail("epoch 0 context");

  r = ethash_hash(ctx, &header, nonce);
  if (!equal(&r.mix_hash, mix_hex) || !equal(&r.final_hash, final_hex))
    return fail("block 0 hash");

  boundary = from_hex(final_hex);
  if (ethash_verify_against_boundary(ctx, &header, &r.mix_hash, nonce,
                                     &boundary) != ETHASH_SUCCESS)
    return fail("block 0 rejected");

  boundary.bytes[31] -= 1;
  if (ethash_verify_against_boundary(ctx, &header, &r.mix_hash, nonce,
                                     &boundary) != ETHASH_INVALID_FINAL_HASH)
    return fail("final hash above the boundary accepted");

  memset(boundary.bytes, 0xff, sizeof boundary.bytes);
  if (ethash_verify_against_boundary(ctx, &header, &r.mix_hash, nonce + 1,
                                     &boundary) != ETHASH_INVALID_MIX_HASH)
    return fail("nonce + 1 accepted");

  ethash_destroy_epoch_context(ctx);

  global = ethash_get_global_epoch_context(0);
  if (global == NULL || global != ethash_get_global_epoch_context(0) ||
      global->light_cache_num_items != 262139)
    return fail("global epoch 0 context");
  r = ethash_hash(global, &header, nonce);
  if (!equal(&r.final_hash, final_hex))
    return fail("block 0 hash with the global context");

  return 0;
}
