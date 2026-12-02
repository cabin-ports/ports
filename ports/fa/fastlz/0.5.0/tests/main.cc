#include <fastlz.h>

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

int main(void)
{
    /* The README's level 1 examples: a literal run then a short match. */
    static const unsigned char ex1[] = {0x03, 0x41, 0x42, 0x43, 0x44, 0x20, 0x02};
    static const unsigned char ex2[] = {0x00, 0x61, 0x40, 0x00};
    static const unsigned char bad[] = {0x40, 0x00, 0x00};
    static unsigned char data[4096], packed[4096 + 4096 / 20 + 66], out[4096];
    char small[6];
    int level, n, i;

    check(FASTLZ_VERSION == 0x000500 && strcmp(FASTLZ_VERSION_STRING, "0.5.0") == 0, "version");

    memset(out, 0, sizeof out);
    n = fastlz_decompress(ex1, sizeof ex1, out, sizeof out);
    check(n == 7 && memcmp(out, "ABCDBCD", 7) == 0, "README example 1");
    n = fastlz_decompress(ex2, sizeof ex2, out, sizeof out);
    check(n == 5 && memcmp(out, "aaaaa", 5) == 0, "README example 2");

    check(fastlz_decompress(ex1, sizeof ex1, small, sizeof small) == 0, "output too small");
    check(fastlz_decompress(bad, sizeof bad, out, sizeof out) == 0, "unknown block tag");

    for (i = 0; i < (int)sizeof data; i++) data[i] = (unsigned char)("fastlz "[i % 7]);
    for (level = 1; level <= 2; level++) {
        int c = fastlz_compress_level(level, data, sizeof data, packed);
        check(c > 0 && c < 200, "repetitive data compresses");
        check((packed[0] >> 5) == level - 1, "level bits");
        memset(out, 0, sizeof out);
        n = fastlz_decompress(packed, c, out, sizeof out);
        check(n == (int)sizeof data && memcmp(out, data, sizeof data) == 0, "round trip");
    }
    return ok ? 0 : 1;
}
