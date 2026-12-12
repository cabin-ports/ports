// The C++ consumer: encodes two field lines with the static table only, one
// of them never-indexed, checks the bytes against RFC 9204 and RFC 7541's
// Huffman code, and decodes them back in HTTP/1.x form.
#include <lsqpack.h>
#include <lsxpack_header.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

struct HeaderBlock {
    lsxpack_header xhdr;
    char buf[256];
    std::vector<std::string> lines;
    std::vector<bool> never_index;
};

void unblocked(void *) {}

lsxpack_header *prepare_decode(void *ctx, lsxpack_header *xhdr,
                               size_t space) {
    HeaderBlock *hb = static_cast<HeaderBlock *>(ctx);
    // The first call hands out the whole buffer, so a request to grow it
    // cannot be met.
    if (xhdr || space > sizeof(hb->buf))
        return NULL;
    lsxpack_header_prepare_decode(&hb->xhdr, hb->buf, 0, sizeof(hb->buf));
    return &hb->xhdr;
}

int process_header(void *ctx, lsxpack_header *xhdr) {
    HeaderBlock *hb = static_cast<HeaderBlock *>(ctx);
    check(xhdr->dec_overhead == 4, "HTTP/1.x overhead");
    hb->lines.push_back(std::string(lsxpack_header_get_name(xhdr),
                                    lsxpack_header_get_dec_size(xhdr)));
    hb->never_index.push_back((xhdr->flags & LSXPACK_NEVER_INDEX) != 0);
    return 0;
}

}  // namespace

int main() {
    const char *const in[][2] = {
        {":status", "200"},  // static entry 25
        {"x-cabin", "1"},    // literal Huffman name, raw value, never indexed
    };
    const lsqpack_enc_flags flags[] = {
        static_cast<lsqpack_enc_flags>(0),
        LQEF_NEVER_INDEX,
    };
    const unsigned char expected[] = {
        0x00, 0x00,                                      // prefix
        0xd9,                                            // indexed 25
        0x3d, 0xf2, 0xb1, 0x07, 0x19, 0xaa, 0x01, 0x31,  // literal, N set
    };

    lsqpack_enc enc;
    lsqpack_enc_preinit(&enc, NULL);
    check(lsqpack_enc_start_header(&enc, 0, 0) == 0, "start header");
    unsigned char block[64];
    size_t off = 2;
    for (size_t i = 0; i < 2; ++i) {
        const std::string field = std::string(in[i][0]) + in[i][1];
        const size_t name_len = std::strlen(in[i][0]);
        lsxpack_header xhdr;
        lsxpack_header_set_offset2(&xhdr, field.data(), 0, name_len, name_len,
                                   field.size() - name_len);
        unsigned char enc_buf[16];
        size_t enc_sz = sizeof(enc_buf);
        size_t hea_sz = sizeof(block) - off;
        check(lsqpack_enc_encode(&enc, enc_buf, &enc_sz, block + off, &hea_sz,
                                 &xhdr, flags[i]) == LQES_OK, "encode");
        check(enc_sz == 0, "no encoder stream output");
        off += hea_sz;
    }
    check(lsqpack_enc_end_header(&enc, block, 2, NULL) == 2,
          "header block prefix size");
    check(off == sizeof(expected) && std::memcmp(block, expected, off) == 0,
          "encoded header block");
    lsqpack_enc_cleanup(&enc);

    const lsqpack_dec_hset_if hset_if = {unblocked, prepare_decode,
                                         process_header};
    lsqpack_dec dec;
    lsqpack_dec_init(&dec, NULL, 0, 0, &hset_if, LSQPACK_DEC_OPT_HTTP1X);
    HeaderBlock hb;
    const unsigned char *p = block;
    unsigned char ack[LSQPACK_LONGEST_HEADER_ACK];
    size_t ack_sz = sizeof(ack);
    check(lsqpack_dec_header_in(&dec, &hb, 0, off, &p, off, ack, &ack_sz) ==
              LQRHS_DONE, "header block decoded");
    check(p == block + off, "header block consumed");
    check(ack_sz == 0, "no section acknowledgment");
    lsqpack_dec_cleanup(&dec);

    check(hb.lines.size() == 2, "field count");
    check(hb.lines.size() == 2 && hb.lines[0] == ":status: 200\r\n" &&
              hb.lines[1] == "x-cabin: 1\r\n", "decoded lines");
    check(hb.never_index.size() == 2 && !hb.never_index[0] &&
              hb.never_index[1], "never-index flags");

    if (failures == 0)
        std::printf("ls-qpack C++ consumer: OK\n");
    return failures != 0;
}
