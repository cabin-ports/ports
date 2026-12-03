/* Opens no socket: rats_create() only gets configs it refuses before a node exists. */
#include <librats/bindings/rats.h>
#include <librats/crypto/blake2b.h>
#include <librats/crypto/blake2s.h>
#include <librats/crypto/chacha.h>
#include <librats/crypto/chachapoly.h>
#include <librats/crypto/curve25519.h>
#include <librats/crypto/hkdf.h>
#include <librats/crypto/poly1305.h>
#include <librats/crypto/sha256.h>
#include <librats/crypto/sha512.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__,        \
                    __LINE__, #c);                                  \
            ++failures;                                             \
        }                                                           \
    } while (0)

/* Whether the n bytes at p spell the lowercase hex string `hex`. */
static int hex_is(const uint8_t *p, size_t n, const char *hex) {
    char buf[3];
    size_t i;
    if (strlen(hex) != 2 * n) return 0;
    for (i = 0; i < n; ++i) {
        sprintf(buf, "%02x", p[i]);
        if (memcmp(buf, hex + 2 * i, 2) != 0) return 0;
    }
    return 1;
}

static void unhex(const char *hex, uint8_t *out) {
    size_t i;
    for (i = 0; hex[2 * i]; ++i) {
        unsigned v;
        sscanf(hex + 2 * i, "%2x", &v);
        out[i] = (uint8_t)v;
    }
}

static const char sunscreen[] =
    "Ladies and Gentlemen of the class of '99: If I could offer you only one "
    "tip for the future, sunscreen would be it.";

static void version(void) {
    int major = -1, minor = -1, patch = -1, build = -1;
    rats_version(&major, &minor, &patch, &build);
    CHECK(major == 3 && minor == 0 && patch == 7 && build == 0);
    rats_version(NULL, NULL, NULL, NULL);
    CHECK(strcmp(rats_version_string(), "3.0.7.0") == 0);
    CHECK(strcmp(rats_git_describe(), "3.0.7") == 0);
    CHECK(rats_abi() == ((3u << 16) | (0u << 8) | 7u));
}

static void names(void) {
    CHECK(strcmp(rats_error_str(RATS_OK), "RATS_OK") == 0);
    CHECK(strcmp(rats_error_str(RATS_ERR_NO_SUCH_PEER), "RATS_ERR_NO_SUCH_PEER") == 0);
    CHECK(strcmp(rats_error_str((rats_error_t)42), "RATS_ERR_UNKNOWN") == 0);
    CHECK(strcmp(rats_close_reason_str(RATS_CLOSE_SLOW_CONSUMER),
                 "RATS_CLOSE_SLOW_CONSUMER") == 0);
    CHECK(strcmp(rats_close_reason_str((rats_close_reason_t)42), "RATS_CLOSE_UNKNOWN") == 0);
    rats_strings_free(NULL, 3);
}

/* rats_create() returns NULL for a config no node can run with. */
static void configs(void) {
    rats_config_t c;

    memset(&c, 0, sizeof c);
    c.security = (rats_security_t)2;
    CHECK(rats_create(&c) == NULL);

    memset(&c, 0, sizeof c);
    c.transports = 0x4u;
    CHECK(rats_create(&c) == NULL);

    memset(&c, 0, sizeof c);
    c.transports = RATS_TRANSPORT_MASK_UDP;
    c.preferred_transport = RATS_TRANSPORT_TCP;
    CHECK(rats_create(&c) == NULL);

    memset(&c, 0, sizeof c);
    c.preferred_transport = RATS_TRANSPORT_RELAY;
    CHECK(rats_create(&c) == NULL);

    memset(&c, 0, sizeof c);
    c.congestion_control = (rats_congestion_t)2;
    CHECK(rats_create(&c) == NULL);
}

/* FIPS 180-2 and RFC 7693 Appendices A and B. */
static void hashes(void) {
    static const char m448[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    uint8_t out[64];
    rats_sha256_context_t s256;
    rats_sha512_context_t s512;
    rats_blake2b_context_t b2b;
    rats_blake2s_context_t b2s;

    rats_sha256_hash(out, "abc", 3);
    CHECK(hex_is(out, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
    rats_sha256_reset(&s256);
    rats_sha256_update(&s256, m448, 20);
    rats_sha256_update(&s256, m448 + 20, sizeof m448 - 1 - 20);
    rats_sha256_finish(&s256, out);
    CHECK(hex_is(out, 32, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));

    rats_sha512_hash(out, "abc", 3);
    CHECK(hex_is(out, 64,
                 "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
                 "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"));
    rats_sha512_reset(&s512);
    rats_sha512_update(&s512, m448, sizeof m448 - 1);
    rats_sha512_finish(&s512, out);
    CHECK(hex_is(out, 64,
                 "204a8fc6dda82f0a0ced7beb8e08a41657c16ef468b228a8279be331a703c335"
                 "96fd15c13b1b07f9aa1d3bea57789ca031ad85c7a71dd70354ec631238ca3445"));

    rats_blake2b_reset(&b2b);
    rats_blake2b_update(&b2b, "abc", 3);
    rats_blake2b_finish(&b2b, out);
    CHECK(hex_is(out, 64,
                 "ba80a53f981c4d0d6a2797b69f12f6e94c212f14685ac4b74b12bb6fdbffa2d1"
                 "7d87c5392aab792dc252d5de4533cc9518d38aa8dbf1925ab92386edd4009923"));

    rats_blake2s_reset(&b2s);
    rats_blake2s_update(&b2s, "abc", 3);
    rats_blake2s_finish(&b2s, out);
    CHECK(hex_is(out, 32, "508c5e8c327c14e2e1a72ba34eeb452f37458b209ed63a294d999b4c86675982"));
}

/* RFC 4231 test case 2 and RFC 5869 test case 1. */
static void kdf(void) {
    static const char data[] = "what do ya want for nothing?";
    uint8_t ikm[22], salt[13], info[10], prk[32], okm[42];
    size_t i;

    rats_hmac_sha256((const uint8_t *)"Jefe", 4, (const uint8_t *)data, sizeof data - 1, prk);
    CHECK(hex_is(prk, 32, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"));

    memset(ikm, 0x0b, sizeof ikm);
    for (i = 0; i < sizeof salt; ++i) salt[i] = (uint8_t)i;
    for (i = 0; i < sizeof info; ++i) info[i] = (uint8_t)(0xf0 + i);
    rats_hkdf_sha256_extract(salt, sizeof salt, ikm, sizeof ikm, prk);
    CHECK(hex_is(prk, 32, "077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5"));
    rats_hkdf_sha256(salt, sizeof salt, ikm, sizeof ikm, info, sizeof info, okm, sizeof okm);
    CHECK(hex_is(okm, 42,
                 "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf"
                 "34007208d5b887185865"));
}

/* RFC 8439 2.4.2, 2.5.2 and A.1 #1.  The AEAD reads only the last eight nonce
 * bytes, so it gets 2.8.2's inputs with the first four zeroed; expected bytes
 * from pyca/cryptography. */
static void ciphers(void) {
    uint8_t key[32], nonce[12], aad[12], counter[8] = {1};
    uint8_t buf[sizeof sunscreen - 1 + 16], back[sizeof sunscreen - 1];
    const size_t n = sizeof sunscreen - 1;
    rats_chacha_ctx chacha;
    size_t i;

    for (i = 0; i < 32; ++i) key[i] = (uint8_t)i;
    unhex("0000004a00000000", nonce);
    rats_chacha_keysetup(&chacha, key, 256);
    rats_chacha_ivsetup(&chacha, nonce, counter);
    rats_chacha_encrypt_bytes(&chacha, (const uint8_t *)sunscreen, buf, (uint32_t)n);
    CHECK(hex_is(buf, n,
                 "6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0b"
                 "f91b65c5524733ab8f593dabcd62b3571639d624e65152ab8f530c359f0861d8"
                 "07ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab7793736"
                 "5af90bbf74a35be6b40b8eedf2785e42874d"));

    memset(key, 0, sizeof key);
    memset(buf, 0, 64);
    rats_chacha_keysetup(&chacha, key, 256);
    rats_chacha_ivsetup(&chacha, key, NULL);
    rats_chacha_encrypt_bytes(&chacha, buf, buf, 64);
    CHECK(hex_is(buf, 64,
                 "76b8e0ada0f13d90405d6ae55386bd28bdd219b8a08ded1aa836efcc8b770dc7"
                 "da41597c5157488d7724e03fb8d84a376a43b8f41518a11cc387b669b2ee6586"));

    unhex("85d6be7857556d337f4452fe42d506a80103808afb0db2fd4abff6af4149f51b", key);
    rats_poly1305_auth(buf, (const uint8_t *)"Cryptographic Forum Research Group", 34, key);
    CHECK(hex_is(buf, 16, "a8061dc1305136c6c22b8baf0c0127a9"));
    CHECK(rats_poly1305_power_on_self_test() == 1);

    for (i = 0; i < 32; ++i) key[i] = (uint8_t)(0x80 + i);
    unhex("000000004041424344454647", nonce);
    unhex("50515253c0c1c2c3c4c5c6c7", aad);
    CHECK(rats_chachapoly_encrypt(key, nonce, aad, sizeof aad, (const uint8_t *)sunscreen, n,
                                  buf) == n + 16);
    CHECK(hex_is(buf, n,
                 "a479cb54628946d6f4042a8e384ef4bd2fbc7330b8be55eb2d8dc18aaa51d66a"
                 "8ec1f8d3619a258db0ac56956015b7b4937e9b8e6aa957b3dc0214d803d77660"
                 "aabc913092971da8f207171ce7843608162e2e759d8efc25d8d0936990af63c8"
                 "20ba87e8a955b5c8274ef7d10f6fafd04647"));
    CHECK(hex_is(buf + n, 16, "2dbf189b668bd430aef9147e99cb6c89"));
    CHECK(rats_chachapoly_decrypt(key, nonce, aad, sizeof aad, buf, n + 16, back) == n);
    CHECK(memcmp(back, sunscreen, n) == 0);
    buf[0] ^= 1;
    CHECK(rats_chachapoly_decrypt(key, nonce, aad, sizeof aad, buf, n + 16, back) ==
          RATS_CHACHAPOLY_DECRYPT_FAILED);
}

/* RFC 7748 6.1. */
static void x25519(void) {
    uint8_t alice[32], bob[32], out[32];
    unhex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", alice);
    unhex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb", bob);
    CHECK(rats_curve25519_donna(out, alice, rats_curve25519_basepoint) == 0);
    CHECK(hex_is(out, 32, "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a"));
    rats_curve25519_donna(out, bob, rats_curve25519_basepoint);
    CHECK(hex_is(out, 32, "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f"));
    rats_curve25519_donna(out, alice, out);
    CHECK(hex_is(out, 32, "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742"));
}

int main(void) {
    version();
    names();
    configs();
    hashes();
    kdf();
    ciphers();
    x25519();
    if (failures == 0) puts("librats C API: ok");
    return failures != 0;
}
