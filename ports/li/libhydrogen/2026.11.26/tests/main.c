#include <hydrogen.h>

#include <stdio.h>
#include <string.h>

static int ok = 1;

static void check(int pass, const char *what)
{
    if (!pass) {
        fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

static int hex_is(const uint8_t *bin, size_t len, const char *expected)
{
    char hex[2 * 100 + 1];
    return hydro_bin2hex(hex, sizeof hex, bin, len) != NULL && strcmp(hex, expected) == 0;
}

int main(void)
{
    static const char ctx[hydro_hash_CONTEXTBYTES + 1] = "libtests";
    uint8_t dk[hydro_random_SEEDBYTES] = {0};
    uint8_t key[hydro_hash_KEYBYTES];
    uint8_t msg[1000];
    uint8_t h[hydro_hash_BYTES];
    uint8_t sub[32];
    size_t i;

    check(hydro_init() == 0, "hydro_init");

    /* Vectors from upstream's tests/tests.c (test_kdf, test_hash). */
    hydro_random_buf_deterministic(key, sizeof key, dk);
    hydro_kdf_derive_from_key(sub, 16, 1, ctx, key);
    check(hex_is(sub, 16, "af8019d3516d4ba6c80a7ea5a87e4d77"), "kdf subkey 1");
    hydro_kdf_derive_from_key(sub, 16, 2, ctx, key);
    check(hex_is(sub, 16, "af8c4cba4e1f36c293631cc7001717dd"), "kdf subkey 2");
    hydro_kdf_derive_from_key(sub, 32, 0, ctx, key);
    check(hex_is(sub, 32, "ff9345489dea1e4fe59194cea8794c9b0af9380c2d18c3ab38eeef2af95c1e26"),
          "kdf subkey 0");

    /* Replays test_hash: msg ends as the last chunk fed to the streaming hash. */
    hydro_increment(dk, sizeof dk);
    for (i = 0; i <= sizeof msg; i++) {
        hydro_random_buf_deterministic(msg, i, dk);
        hydro_increment(dk, sizeof dk);
    }
    hydro_hash_hash(h, sizeof h, msg, sizeof msg, ctx, key);
    check(hex_is(h, sizeof h, "7dfa45ce18210e2422fd658bf7beccb6e534e44f99ae359f4af3ba41af8ca463"),
          "hash");

    {
        hydro_hash_state st;
        uint8_t h2[hydro_hash_BYTES];
        hydro_hash_init(&st, ctx, key);
        hydro_hash_update(&st, msg, 300);
        hydro_hash_update(&st, msg + 300, sizeof msg - 300);
        hydro_hash_final(&st, h2, sizeof h2);
        check(hydro_equal(h, h2, sizeof h), "incremental hash equals one-shot");
    }

    {
        uint8_t c[hydro_secretbox_HEADERBYTES + 25];
        uint8_t m2[25];
        hydro_secretbox_encrypt(c, msg, 25, 7, ctx, key);
        check(hydro_secretbox_decrypt(m2, c, sizeof c, 7, ctx, key) == 0 &&
                  memcmp(m2, msg, 25) == 0,
              "secretbox round trip");
        check(hydro_secretbox_decrypt(m2, c, sizeof c, 8, ctx, key) != 0, "secretbox message id");
        for (i = 0; i < sizeof c; i++) {
            c[i] ^= 1;
            check(hydro_secretbox_decrypt(m2, c, sizeof c, 7, ctx, key) != 0,
                  "secretbox rejects a tampered byte");
            c[i] ^= 1;
        }
    }

    {
        uint8_t bin[8];
        const char *rest;
        check(hydro_hex2bin(bin, sizeof bin, "#452a#", 6, "#", &rest) == 2 && bin[0] == 0x45 &&
                  bin[1] == 0x2a,
              "hex2bin with ignored characters");
        check(hydro_hex2bin(bin, sizeof bin, "45zz", 4, NULL, NULL) == -1, "hex2bin rejects junk");
    }

    {
        unsigned char buf[32] = {1, 2, 3};
        check(hydro_pad(buf, 10, 16, sizeof buf) == 16 && hydro_unpad(buf, 16, 16) == 10,
              "pad and unpad");
        buf[15] ^= 1;
        check(hydro_unpad(buf, 16, 16) == -1, "unpad rejects a corrupted pad");
    }

    if (ok)
        puts("ok");
    return ok ? 0 : 1;
}
