#include <hydrogen.h>

#include <cstdio>
#include <cstring>

static int ok = 1;

static void check(bool pass, const char *what)
{
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

int main()
{
    const char ctx[hydro_sign_CONTEXTBYTES + 1] = "libtests";
    const uint8_t seed[hydro_sign_SEEDBYTES] = {0};
    const uint8_t msg[] = "cabin consumer test";

    check(hydro_init() == 0, "hydro_init");

    hydro_sign_keypair kp;
    hydro_sign_keygen_deterministic(&kp, seed);
    char pk_hex[2 * hydro_sign_PUBLICKEYBYTES + 1];
    hydro_bin2hex(pk_hex, sizeof pk_hex, kp.pk, sizeof kp.pk);
    check(std::strcmp(pk_hex, "cd385188694421d3d024543d03b95740abdeaa96121a2fabbbb1e2c77f603c69") == 0, "deterministic public key");

    uint8_t sig[hydro_sign_BYTES];
    hydro_sign_create(sig, msg, sizeof msg, ctx, kp.sk);
    check(hydro_sign_verify(sig, msg, sizeof msg, ctx, kp.pk) == 0, "verify");
    check(hydro_sign_verify(sig, msg, sizeof msg - 1, ctx, kp.pk) != 0, "verify other length");
    check(hydro_sign_verify(sig, msg, sizeof msg, "othrctx!", kp.pk) != 0, "verify other context");
    sig[hydro_sign_BYTES - 1] ^= 1;
    check(hydro_sign_verify(sig, msg, sizeof msg, ctx, kp.pk) != 0, "verify tampered signature");

    hydro_kx_keypair server;
    hydro_kx_keygen(&server);
    uint8_t psk[hydro_kx_PSKBYTES] = {1};
    uint8_t packet[hydro_kx_N_PACKET1BYTES];
    hydro_kx_session_keypair client_kp, server_kp;
    check(hydro_kx_n_1(&client_kp, packet, psk, server.pk) == 0, "kx n 1");
    check(hydro_kx_n_2(&server_kp, packet, psk, &server) == 0, "kx n 2");
    check(hydro_equal(client_kp.tx, server_kp.rx, hydro_kx_SESSIONKEYBYTES), "kx session keys");
    packet[0] ^= 1;
    check(hydro_kx_n_2(&server_kp, packet, psk, &server) != 0, "kx rejects a tampered packet");

    if (ok)
        std::puts("ok");
    return ok ? 0 : 1;
}
