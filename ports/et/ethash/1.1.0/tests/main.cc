#include <ethash/ethash.hpp>
#include <ethash/global_context.hpp>
#include <ethash/keccak.hpp>

#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>
#include <system_error>

namespace {

int fail(const char* what) {
  std::cerr << "ethash: " << what << '\n';
  return 1;
}

ethash::hash256 from_hex(const std::string& hex) {
  ethash::hash256 h{};
  for (std::size_t i = 0; i < sizeof(h.bytes); ++i)
    h.bytes[i] = static_cast<std::uint8_t>(std::stoul(hex.substr(2 * i, 2), nullptr, 16));
  return h;
}

bool equal(const ethash::hash256& a, const std::string& hex) {
  const ethash::hash256 b = from_hex(hex);
  return std::memcmp(a.bytes, b.bytes, sizeof(b.bytes)) == 0;
}

}  // namespace

int main() {
  // Block 0 of upstream's test/unittests/test_cases.hpp.
  const ethash::hash256 header =
      from_hex("2a8de2adf89af77358250bf908bf04ba94a6e8c3ba87775564a41d269a05e4ce");
  const std::uint64_t nonce = 0x4242424242424242;
  const std::string mix_hex = "58f759ede17a706c93f13030328bcea40c1d1341fb26f2facd21ceb0dae57017";
  const std::string final_hex = "dd47fd2d98db51078356852d7c4014e6a5d6c387c35f40e2875b74a256ed7906";

  if (!equal(ethash::keccak256(reinterpret_cast<const std::uint8_t*>(""), 0),
             "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470"))
    return fail("keccak256 of the empty string");

  if (ethash::find_epoch_number(ethash::calculate_epoch_seed(1)) != 1)
    return fail("epoch of the epoch 1 seed");

  const ethash::epoch_context& context = ethash::get_global_epoch_context(0);
  if (&context != &ethash::get_global_epoch_context(0) || context.epoch_number != 0 ||
      context.light_cache_num_items != 262139)
    return fail("global epoch 0 context");

  const ethash::result r = ethash::hash(context, header, nonce);
  if (!equal(r.mix_hash, mix_hex) || !equal(r.final_hash, final_hex))
    return fail("block 0 hash");

  if (ethash::verify_against_boundary(context, header, r.mix_hash, nonce, from_hex(final_hex)))
    return fail("block 0 rejected");

  const std::error_code ec = ethash::verify_against_boundary(
      context, header, r.mix_hash, nonce + 1, from_hex(std::string(64, 'f')));
  if (ec != ETHASH_INVALID_MIX_HASH || std::string(ec.category().name()) != "ethash" ||
      ec.message() != "invalid mix hash")
    return fail("nonce + 1 accepted");

  return 0;
}
