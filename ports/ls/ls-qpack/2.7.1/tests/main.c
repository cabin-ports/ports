/* The C consumer: decodes RFC 9204 Appendix B.1's field section in two
 * chunks, then encodes three field lines with the static table only and
 * decodes them back.  The expected bytes follow RFC 9204 and RFC 7541's
 * Huffman code; the hashes are XXH32 with lsqpack.c's seed 39378473,
 * computed independently of this library and of xxHash. */
#include <lsqpack.h>
#include <lsxpack_header.h>

#include <stdio.h>
#include <string.h>

#define MAX_FIELDS 4

struct field {
    char name[32];
    char value[32];
    unsigned name_len, value_len;
    uint32_t name_hash, nameval_hash;
};

struct hblock {
    struct lsxpack_header xhdr;
    char buf[256];
    struct field fields[MAX_FIELDS];
    unsigned count;
};

static int failures;

static void check(int ok, const char *what)
{
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static void unblocked(void *ctx)
{
    (void) ctx;
}

static struct lsxpack_header *prepare_decode(void *ctx,
                                             struct lsxpack_header *xhdr,
                                             size_t space)
{
    struct hblock *hb = ctx;

    /* The first call hands out the whole buffer, so a request to grow it
     * cannot be met. */
    if (xhdr || space > sizeof(hb->buf))
        return NULL;
    lsxpack_header_prepare_decode(&hb->xhdr, hb->buf, 0, sizeof(hb->buf));
    return &hb->xhdr;
}

static int process_header(void *ctx, struct lsxpack_header *xhdr)
{
    struct hblock *hb = ctx;
    struct field *f;

    if (hb->count == MAX_FIELDS || xhdr->name_len >= sizeof(f->name)
        || xhdr->val_len >= sizeof(f->value))
        return -1;
    f = &hb->fields[hb->count++];
    memcpy(f->name, lsxpack_header_get_name(xhdr), xhdr->name_len);
    f->name[xhdr->name_len] = '\0';
    memcpy(f->value, lsxpack_header_get_value(xhdr), xhdr->val_len);
    f->value[xhdr->val_len] = '\0';
    f->name_len = xhdr->name_len;
    f->value_len = xhdr->val_len;
    f->name_hash = (xhdr->flags & LSXPACK_NAME_HASH) ? xhdr->name_hash : 0;
    f->nameval_hash =
        (xhdr->flags & LSXPACK_NAMEVAL_HASH) ? xhdr->nameval_hash : 0;
    return 0;
}

static const struct lsqpack_dec_hset_if hset_if = {
    unblocked,
    prepare_decode,
    process_header,
};

static void check_field(const struct hblock *hb, unsigned i, const char *name,
                        const char *value, uint32_t name_hash,
                        uint32_t nameval_hash)
{
    const struct field *f = &hb->fields[i];

    check(i < hb->count, name);
    check(f->name_len == strlen(name) && strcmp(f->name, name) == 0,
          "field name");
    check(f->value_len == strlen(value) && strcmp(f->value, value) == 0,
          "field value");
    check(f->name_hash == name_hash, "name hash");
    check(f->nameval_hash == nameval_hash, "name and value hash");
}

/* Decodes `size' bytes, the first `first' of them with lsqpack_dec_header_in
 * and the rest with lsqpack_dec_header_read. */
static void decode(const unsigned char *block, size_t size, size_t first,
                   struct hblock *hb)
{
    struct lsqpack_dec dec;
    const unsigned char *p = block;
    unsigned char ack[LSQPACK_LONGEST_HEADER_ACK];
    size_t ack_sz = sizeof(ack);
    enum lsqpack_read_header_status st;

    memset(hb, 0, sizeof(*hb));
    lsqpack_dec_init(&dec, NULL, 0, 0, &hset_if,
                     LSQPACK_DEC_OPT_HASH_NAME | LSQPACK_DEC_OPT_HASH_NAMEVAL);
    st = lsqpack_dec_header_in(&dec, hb, 0, size, &p, first, ack, &ack_sz);
    if (first < size) {
        check(st == LQRHS_NEED, "first chunk needs more");
        check(p == block + first, "first chunk consumed");
        st = lsqpack_dec_header_read(&dec, hb, &p, size - first, ack,
                                     &ack_sz);
    }
    check(st == LQRHS_DONE, "header block decoded");
    check(p == block + size, "header block consumed");
    /* Required Insert Count 0: no Section Acknowledgment (RFC 9204 4.4.1). */
    check(ack_sz == 0, "no section acknowledgment");
    lsqpack_dec_cleanup(&dec);
}

int main(void)
{
    static const unsigned char rfc_b1[] = {
        0x00, 0x00, 0x51, 0x0b, 0x2f, 0x69, 0x6e, 0x64,
        0x65, 0x78, 0x2e, 0x68, 0x74, 0x6d, 0x6c,
    };
    static const struct {
        const char *name, *value;
    } in[] = {
        {":method", "GET"},     /* static entry 17 */
        {"user-agent", "cabin"}, /* static name 95, Huffman value */
        {"x-cabin", "1"},       /* literal Huffman name, raw value */
    };
    static const unsigned char expected[] = {
        0x00, 0x00,                                     /* prefix */
        0xd1,                                           /* indexed 17 */
        0x5f, 0x50, 0x84, 0x20, 0xe3, 0x35, 0x5f,       /* name ref 95 */
        0x2d, 0xf2, 0xb1, 0x07, 0x19, 0xaa, 0x01, 0x31, /* literal */
    };
    struct hblock hb;
    struct lsqpack_enc enc;
    struct lsxpack_header xhdr;
    unsigned char block[64], enc_buf[16];
    char field_buf[32];
    size_t off = 2, enc_sz, hea_sz, n;
    enum lsqpack_enc_header_flags hflags;
    unsigned i;

    decode(rfc_b1, sizeof(rfc_b1), 7, &hb);
    check(hb.count == 1, "B.1 field count");
    check_field(&hb, 0, ":path", "/index.html", 0x3513518du, 0x8351136fu);

    lsqpack_enc_preinit(&enc, NULL);
    check(lsqpack_enc_start_header(&enc, 4, 0) == 0, "start header");
    for (i = 0; i < sizeof(in) / sizeof(in[0]); ++i) {
        n = strlen(in[i].name);
        memcpy(field_buf, in[i].name, n);
        memcpy(field_buf + n, in[i].value, strlen(in[i].value));
        lsxpack_header_set_offset2(&xhdr, field_buf, 0, n, n,
                                   strlen(in[i].value));
        enc_sz = sizeof(enc_buf);
        hea_sz = sizeof(block) - off;
        check(lsqpack_enc_encode(&enc, enc_buf, &enc_sz, block + off, &hea_sz,
                                 &xhdr, 0) == LQES_OK, "encode");
        check(enc_sz == 0, "no encoder stream output");
        off += hea_sz;
    }
    check(lsqpack_enc_end_header(&enc, block, 2, &hflags) == 2,
          "header block prefix size");
    check(hflags == 0, "header block flags");
    check(off == sizeof(expected) && memcmp(block, expected, off) == 0,
          "encoded header block");
    lsqpack_enc_cleanup(&enc);

    decode(block, off, off, &hb);
    check(hb.count == 3, "round trip field count");
    check_field(&hb, 0, ":method", "GET", 0xc7742be4u, 0x25d95a15u);
    check_field(&hb, 1, "user-agent", "cabin", 0x34c0456au, 0xbd2bbfb1u);
    check_field(&hb, 2, "x-cabin", "1", 0x3d53264fu, 0xbb6345bdu);

    if (failures == 0)
        printf("ls-qpack C consumer: OK\n");
    return failures != 0;
}
