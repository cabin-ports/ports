// The C++ consumer: float input through the bundled resampler (32 kHz mono,
// callbacks), and 5.1 (channel mapping family 1) through the pull API.  Both
// streams are checked structurally, never by their compressed bytes.
#include <opusenc.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures;

#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

typedef std::vector<unsigned char> Bytes;

int sink_write(void *user, const unsigned char *ptr, opus_int32 len) {
    static_cast<Bytes *>(user)->insert(static_cast<Bytes *>(user)->end(), ptr, ptr + len);
    return 0;
}

int sink_close(void *) { return 0; }

const OpusEncCallbacks callbacks = {sink_write, sink_close};

unsigned long le(const unsigned char *p, int bytes) {
    unsigned long v = 0;
    for (int i = bytes - 1; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

// The Ogg page checksum: CRC-32, polynomial 0x04c11db7, no reflection.
unsigned int ogg_crc(const unsigned char *p, std::size_t n) {
    unsigned int crc = 0;
    for (std::size_t i = 0; i < n; i++) {
        crc ^= static_cast<unsigned int>(p[i]) << 24;
        for (int k = 0; k < 8; k++) crc = (crc & 0x80000000u) ? (crc << 1) ^ 0x04c11db7u : crc << 1;
    }
    return crc;
}

struct Stream {
    std::vector<Bytes> packets;
    unsigned long final_granule;
    bool ended;
    int pages;
};

// Splits `data` into Ogg pages, checking every page header and checksum.
Stream parse(const Bytes &data, unsigned int serialno) {
    Stream st;
    st.final_granule = 0;
    st.ended = false;
    st.pages = 0;
    Bytes packet;
    std::size_t off = 0;
    while (off + 27 <= data.size()) {
        const unsigned char *h = &data[off];
        CHECK(std::memcmp(h, "OggS", 4) == 0 && h[4] == 0);
        const int nseg = h[26];
        std::size_t body = 0;
        for (int i = 0; i < nseg; i++) body += h[27 + i];
        const std::size_t len = 27 + nseg + body;
        if (off + len > data.size()) {
            CHECK(!"page extends past the data");
            break;
        }
        CHECK(le(h + 14, 4) == serialno);
        CHECK(le(h + 18, 4) == (unsigned long)(st.pages));
        CHECK((h[5] & 2) == (st.pages == 0 ? 2 : 0));
        Bytes copy(h, h + len);
        std::memset(&copy[22], 0, 4);
        CHECK(ogg_crc(&copy[0], len) == le(h + 22, 4));
        CHECK(le(h + 10, 4) == 0);
        st.final_granule = le(h + 6, 4);
        st.ended = (h[5] & 4) != 0;
        std::size_t pos = off + 27 + nseg;
        for (int i = 0; i < nseg; i++) {
            packet.insert(packet.end(), data.begin() + pos, data.begin() + pos + h[27 + i]);
            pos += h[27 + i];
            if (h[27 + i] < 255) {
                st.packets.push_back(packet);
                packet.clear();
            }
        }
        st.pages++;
        off += len;
    }
    CHECK(off == data.size());
    CHECK(packet.empty());
    return st;
}

void check_tags(const Bytes &p) {
    CHECK(p.size() > 12 && std::memcmp(&p[0], "OpusTags", 8) == 0);
    const std::string vendor(reinterpret_cast<const char *>(&p[12]), le(&p[8], 4));
    CHECK(vendor.size() > 14 && vendor.compare(vendor.size() - 14, 14, "libopusenc 0.3") == 0);
    const std::size_t after = 12 + vendor.size();
    CHECK(le(&p[after], 4) == 1);
    CHECK(le(&p[after + 4], 4) == 12);
    CHECK(std::memcmp(&p[after + 8], "COMMENT=pull", 12) == 0);
}

void test_float_resampled() {
    const int rate = 32000;
    const int frames = 20001; // not a whole number of 48 kHz samples
    Bytes out;
    OggOpusComments *comments = ope_comments_create();
    int err = 0;
    OggOpusEnc *enc = ope_encoder_create_callbacks(&callbacks, &out, comments, rate, 1, 0, &err);
    CHECK(enc != 0 && err == OPE_OK);
    ope_comments_destroy(comments);
    if (enc == 0) return;
    CHECK(ope_encoder_ctl(enc, OPE_SET_SERIALNO(424242)) == OPE_OK);
    std::vector<float> pcm(frames);
    for (int n = 0; n < frames; n++) pcm[n] = 0.5f * std::sin(2.0 * 3.14159265358979323846 * 1000.0 * n / rate);
    CHECK(ope_encoder_write_float(enc, &pcm[0], 7000) == OPE_OK);
    CHECK(ope_encoder_write_float(enc, &pcm[7000], frames - 7000) == OPE_OK);
    CHECK(ope_encoder_drain(enc) == OPE_OK);
    ope_encoder_destroy(enc);

    const Stream st = parse(out, 424242);
    CHECK(st.packets.size() > 3);
    CHECK(st.ended);
    const Bytes &head = st.packets[0];
    CHECK(head.size() == 19 && std::memcmp(&head[0], "OpusHead", 8) == 0);
    CHECK(head[8] == 1 && head[9] == 1);
    const unsigned preskip = static_cast<unsigned>(le(&head[10], 2));
    CHECK(preskip > 0);
    CHECK(le(&head[12], 4) == (unsigned long)(rate));
    CHECK(head[18] == 0);
    CHECK(std::memcmp(&st.packets[1][0], "OpusTags", 8) == 0);
    CHECK(st.final_granule == ((unsigned long)(frames) * 48000 + rate - 1) / rate + preskip);
}

void test_surround_pull() {
    const int channels = 6;
    const int frames = 48000;
    OggOpusComments *comments = ope_comments_create();
    CHECK(ope_comments_add(comments, "COMMENT", "pull") == OPE_OK);
    int err = 0;
    OggOpusEnc *enc = ope_encoder_create_pull(comments, 48000, channels, 1, &err);
    CHECK(enc != 0 && err == OPE_OK);
    ope_comments_destroy(comments);
    if (enc == 0) return;
    CHECK(ope_encoder_ctl(enc, OPE_SET_SERIALNO(7)) == OPE_OK);
    std::vector<float> pcm(static_cast<std::size_t>(frames) * channels);
    for (int n = 0; n < frames; n++) {
        for (int c = 0; c < channels; c++) {
            pcm[static_cast<std::size_t>(n) * channels + c] =
                0.25f * std::sin(2.0 * 3.14159265358979323846 * 220.0 * (c + 1) * n / 48000);
        }
    }
    Bytes out;
    CHECK(ope_encoder_write_float(enc, &pcm[0], frames) == OPE_OK);
    CHECK(ope_encoder_drain(enc) == OPE_OK);
    unsigned char *page = 0;
    opus_int32 len = 0;
    while (ope_encoder_get_page(enc, &page, &len, 0) == 1) out.insert(out.end(), page, page + len);
    ope_encoder_destroy(enc);

    const Stream st = parse(out, 7);
    CHECK(st.packets.size() > 3);
    CHECK(st.ended);
    // OpusHead for family 1: 4 streams of which 2 coupled, the Vorbis 5.1 order.
    const Bytes &head = st.packets[0];
    CHECK(head.size() == 21 + channels && std::memcmp(&head[0], "OpusHead", 8) == 0);
    CHECK(head[9] == channels);
    const unsigned preskip = static_cast<unsigned>(le(&head[10], 2));
    CHECK(le(&head[12], 4) == 48000);
    CHECK(head[18] == 1 && head[19] == 4 && head[20] == 2);
    const unsigned char mapping[channels] = {0, 4, 1, 2, 3, 5};
    CHECK(std::memcmp(&head[21], mapping, channels) == 0);
    check_tags(st.packets[1]);
    CHECK(st.final_granule == (unsigned long)(frames) + preskip);
}

} // namespace

int main() {
    test_float_resampled();
    test_surround_pull();
    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("libopusenc: float, resampled and 5.1 pull streams ok");
    return 0;
}
