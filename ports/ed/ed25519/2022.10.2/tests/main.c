/* RFC 8032 section 7.1 tests 1 and 2, signature tampering, seeding, key
   exchange and scalar addition. */
#include <stdio.h>
#include <string.h>

#include <ed25519.h>

static int failures = 0;

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #cond); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static void from_hex(unsigned char *out, const char *hex) {
  static const char digits[] = "0123456789abcdef";
  size_t i;
  for (i = 0; hex[2 * i] != '\0'; ++i) {
    out[i] = (unsigned char)(((strchr(digits, hex[2 * i]) - digits) << 4) |
                             (strchr(digits, hex[2 * i + 1]) - digits));
  }
}

static void check_vector(const char *seed_hex, const char *pub_hex, const char *msg_hex,
                         size_t msg_len, const char *sig_hex) {
  unsigned char seed[32], pub[32], priv[64], expected_pub[32], msg[8], sig[64], expected_sig[64];
  unsigned char bad[64];
  from_hex(seed, seed_hex);
  from_hex(expected_pub, pub_hex);
  from_hex(msg, msg_hex);
  from_hex(expected_sig, sig_hex);

  ed25519_create_keypair(pub, priv, seed);
  CHECK(memcmp(pub, expected_pub, 32) == 0);

  ed25519_sign(sig, msg, msg_len, pub, priv);
  CHECK(memcmp(sig, expected_sig, 64) == 0);
  CHECK(ed25519_verify(sig, msg, msg_len, pub) == 1);

  if (msg_len > 0) {
    msg[0] ^= 1;
    CHECK(ed25519_verify(sig, msg, msg_len, pub) == 0);
  }
  memcpy(bad, sig, 64);
  bad[10] ^= 0x80;
  CHECK(ed25519_verify(bad, msg, msg_len, pub) == 0);
}

int main(void) {
  unsigned char seed_a[32], seed_b[32], pub_a[32], pub_b[32], priv_a[64], priv_b[64];
  unsigned char secret_a[32], secret_b[32], scalar[32], sig[64], pub_c[32];
  unsigned char msg[3] = {1, 2, 3};
  int i;

  check_vector("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
               "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", "", 0,
               "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e"
               "39701cf9b46bd25bf5f0595bbe24655141438e7a100b");
  check_vector("4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
               "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", "72", 1,
               "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f"
               "3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00");

  CHECK(ed25519_create_seed(seed_a) == 0);
  CHECK(ed25519_create_seed(seed_b) == 0);
  CHECK(memcmp(seed_a, seed_b, 32) != 0);

  ed25519_create_keypair(pub_a, priv_a, seed_a);
  ed25519_create_keypair(pub_b, priv_b, seed_b);
  ed25519_key_exchange(secret_a, pub_b, priv_a);
  ed25519_key_exchange(secret_b, pub_a, priv_b);
  CHECK(memcmp(secret_a, secret_b, 32) == 0);
  ed25519_key_exchange(secret_b, pub_a, priv_a);
  CHECK(memcmp(secret_a, secret_b, 32) != 0);

  /* A key pair shifted by a scalar signs under the new public key, which the
     public-key-only path (point addition) reaches too. */
  for (i = 0; i < 32; ++i) scalar[i] = (unsigned char)(i + 1);
  scalar[31] &= 0x0f;
  memcpy(pub_c, pub_a, 32);
  ed25519_add_scalar(pub_c, NULL, scalar);
  ed25519_add_scalar(pub_a, priv_a, scalar);
  CHECK(memcmp(pub_a, pub_c, 32) == 0);
  ed25519_sign(sig, msg, sizeof msg, pub_a, priv_a);
  CHECK(ed25519_verify(sig, msg, sizeof msg, pub_a) == 1);
  CHECK(ed25519_verify(sig, msg, sizeof msg, pub_b) == 0);

  if (failures != 0) return 1;
  puts("ed25519 C ok");
  return 0;
}
