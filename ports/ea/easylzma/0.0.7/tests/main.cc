/* The C++ consumer: compresses "123456789" to LZMA-Alone and lzip through memory callbacks,
 * checks the headers and the lzip footer, and decodes them back. */
#include <easylzma/compress.h>
#include <easylzma/decompress.h>

#include <stdio.h>
#include <string.h>

struct reader {
    const unsigned char* p;
    size_t left;
};

struct writer {
    unsigned char buf[256];
    size_t n;
};

static int read_cb(void* ctx, void* buf, size_t* size) {
    struct reader* r = (struct reader*)ctx;
    if (*size > r->left) *size = r->left;
    memcpy(buf, r->p, *size);
    r->p += *size;
    r->left -= *size;
    return 0;
}

static size_t write_cb(void* ctx, const void* buf, size_t size) {
    struct writer* w = (struct writer*)ctx;
    if (size > sizeof w->buf - w->n) return 0;
    memcpy(w->buf + w->n, buf, size);
    w->n += size;
    return size;
}

static int fail(const char* what) {
    fprintf(stderr, "easylzma C++ test failed: %s\n", what);
    return 1;
}

static int pack(elzma_file_format fmt, struct writer* out) {
    struct reader in;
    elzma_compress_handle h = elzma_compress_alloc();
    int rc;
    in.p = (const unsigned char*)"123456789";
    in.left = 9;
    out->n = 0;
    elzma_compress_config(h, ELZMA_LC_DEFAULT, ELZMA_LP_DEFAULT, ELZMA_PB_DEFAULT, 5,
                          elzma_get_dict_size(9), fmt, 9);
    rc = elzma_compress_run(h, read_cb, &in, write_cb, out, NULL, NULL);
    elzma_compress_free(&h);
    return rc;
}

static int unpack(elzma_file_format fmt, const unsigned char* data, size_t n,
                  struct writer* out) {
    struct reader in;
    elzma_decompress_handle h = elzma_decompress_alloc();
    int rc;
    in.p = data;
    in.left = n;
    out->n = 0;
    rc = elzma_decompress_run(h, read_cb, &in, write_cb, out, fmt);
    elzma_decompress_free(&h);
    return rc;
}

/* The raw LZMA stream both formats wrap, as liblzma encodes the same input
 * with lc=3 lp=0 pb=2 and an 8 KiB dictionary. */
static const unsigned char raw[19] = {0x00, 0x18, 0x8c, 0x82, 0xb6, 0xc4, 0x11, 0x34, 0x5c, 0x4e,
                                      0xe7, 0x10, 0x7d, 0xe0, 0xff, 0xfd, 0x14, 0x80, 0x00};
static const unsigned char lzma_head[13] = {0x5d, 0x00, 0x20, 0x00, 0x00, 0x09, 0x00,
                                            0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
static const unsigned char lzip_head[6] = {'L', 'Z', 'I', 'P', 0x00, 0x0d};
/* CRC-32 of "123456789" is 0xcbf43926; then the size, little endian. */
static const unsigned char lzip_foot[12] = {0x26, 0x39, 0xf4, 0xcb, 0x09, 0x00,
                                            0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

int main(void) {
    struct writer packed, plain;

    if (elzma_get_dict_size(1UL << 20) != (1u << 20)) return fail("dict size of 1 MiB");
    if (elzma_get_dict_size(5000000UL) != (1u << 22)) return fail("dict size of 5 MB");
    if (elzma_get_dict_size(100000000UL) != (1u << 23)) return fail("dict size cap");

    if (pack(ELZMA_lzma, &packed) != ELZMA_E_OK) return fail("lzma compress");
    if (packed.n != 13 + sizeof raw || memcmp(packed.buf, lzma_head, 13) != 0 ||
        memcmp(packed.buf + 13, raw, sizeof raw) != 0) {
        return fail("lzma stream bytes");
    }
    if (unpack(ELZMA_lzma, packed.buf, packed.n, &plain) != ELZMA_E_OK || plain.n != 9 ||
        memcmp(plain.buf, "123456789", 9) != 0) {
        return fail("lzma round trip");
    }

    if (pack(ELZMA_lzip, &packed) != ELZMA_E_OK) return fail("lzip compress");
    if (packed.n != 6 + sizeof raw + 12 || memcmp(packed.buf, lzip_head, 6) != 0 ||
        memcmp(packed.buf + 6, raw, sizeof raw) != 0 ||
        memcmp(packed.buf + 6 + sizeof raw, lzip_foot, 12) != 0) {
        return fail("lzip stream bytes");
    }
    if (unpack(ELZMA_lzip, packed.buf, packed.n, &plain) != ELZMA_E_OK || plain.n != 9 ||
        memcmp(plain.buf, "123456789", 9) != 0) {
        return fail("lzip round trip");
    }

    packed.buf[packed.n - 12] ^= 0xff;
    if (unpack(ELZMA_lzip, packed.buf, packed.n, &plain) != ELZMA_E_CRC32_MISMATCH) {
        return fail("corrupted footer accepted");
    }
    return 0;
}
