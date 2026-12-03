/* The C consumer, in C89 like the header: a generated 440 Hz sine is encoded
 * into memory through ope_encoder_create_callbacks, at 48 kHz stereo and
 * (through the bundled resampler) at 44.1 kHz mono, and the Ogg stream is
 * checked structurally: page headers and checksums, OpusHead, OpusTags, the
 * granule positions and the audio itself after decoding it.  Never the
 * compressed bytes.  Then the error strings and the argument checks. */
#include <opusenc.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265358979323846
#define TONE 440 /* Hz */

static int failures;

#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

struct sink {
    unsigned char *data;
    size_t len;
    size_t cap;
    int closed;
    int fail_writes;
};

static int sink_write(void *user, const unsigned char *ptr, opus_int32 len) {
    struct sink *s = (struct sink *)user;
    if (s->fail_writes) return 1;
    if (s->len + (size_t)len > s->cap) {
        s->cap = (s->len + (size_t)len) * 2;
        s->data = (unsigned char *)realloc(s->data, s->cap);
    }
    memcpy(s->data + s->len, ptr, (size_t)len);
    s->len += (size_t)len;
    return 0;
}

static int sink_close(void *user) {
    ((struct sink *)user)->closed = 1;
    return 0;
}

static const OpusEncCallbacks callbacks = {sink_write, sink_close};

static unsigned long le(const unsigned char *p, int bytes) {
    unsigned long v = 0;
    int i;
    for (i = bytes - 1; i >= 0; i--) v = (v << 8) | p[i];
    return v;
}

/* The Ogg page checksum: CRC-32, polynomial 0x04c11db7, no reflection. */
static unsigned long ogg_crc(const unsigned char *p, size_t n) {
    unsigned long crc = 0;
    size_t i;
    int k;
    for (i = 0; i < n; i++) {
        crc ^= (unsigned long)p[i] << 24;
        for (k = 0; k < 8; k++) {
            crc = (crc & 0x80000000UL) ? ((crc << 1) ^ 0x04c11db7UL) : (crc << 1);
        }
        crc &= 0xffffffffUL;
    }
    return crc;
}

static long sine_sample(long n, int rate) {
    return (long)(16000.0 * sin(2.0 * PI * TONE * (double)n / rate));
}

/* Encodes `frames` frames of the sine in uneven chunks, then drains. */
static int encode(struct sink *s, OggOpusComments *comments, int rate, int channels,
                  long frames, int serialno, int gain) {
    static opus_int16 pcm[1000 * 2];
    int err = 0;
    long done = 0;
    OggOpusEnc *enc = ope_encoder_create_callbacks(&callbacks, s, comments, rate, channels, 0, &err);
    CHECK(enc != NULL);
    CHECK(err == OPE_OK);
    if (enc == NULL) return err;
    CHECK(ope_encoder_ctl(enc, OPE_SET_SERIALNO(serialno)) == OPE_OK);
    CHECK(ope_encoder_ctl(enc, OPE_SET_HEADER_GAIN(gain)) == OPE_OK);
    while (done < frames) {
        int chunk = (int)(frames - done < 997 ? frames - done : 997);
        int i, c;
        for (i = 0; i < chunk; i++) {
            for (c = 0; c < channels; c++) {
                pcm[i * channels + c] = (opus_int16)(c == 0 ? sine_sample(done + i, rate)
                                                            : -sine_sample(done + i, rate));
            }
        }
        err = ope_encoder_write(enc, pcm, chunk);
        CHECK(err == OPE_OK);
        done += chunk;
    }
    err = ope_encoder_drain(enc);
    CHECK(err == OPE_OK);
    ope_encoder_destroy(enc);
    return err;
}

/* Walks the pages of an encoded stream and checks everything but the
 * compressed payload. */
static void check_stream(const struct sink *s, int rate, int channels, long frames,
                         unsigned long serialno, int gain, const char *const *tags, int ntags) {
    static unsigned char packet[8192];
    static opus_int16 decoded[48000 * 2];
    const unsigned char *d = s->data;
    size_t off = 0;
    size_t plen = 0;
    int page = 0, npackets = 0, preskip = 0;
    long total_samples = 0;
    unsigned long last_granule = 0, final_granule = 0, expect_final = 0;
    int err = 0;
    OpusDecoder *dec = opus_decoder_create(48000, channels, &err);
    OpusEncoder *ref = opus_encoder_create(48000, channels, OPUS_APPLICATION_AUDIO, &err);
    opus_int32 lookahead = 0;
    CHECK(dec != NULL && ref != NULL);
    opus_encoder_ctl(ref, OPUS_GET_LOOKAHEAD(&lookahead));
    opus_encoder_destroy(ref);
    CHECK(s->closed);

    while (off + 27 <= s->len) {
        const unsigned char *h = d + off;
        int nseg = h[26], i;
        size_t body = 0, pagelen;
        unsigned char *copy;
        unsigned long crc;
        size_t seg_off;
        CHECK(memcmp(h, "OggS", 4) == 0);
        CHECK(h[4] == 0);
        for (i = 0; i < nseg; i++) body += h[27 + i];
        pagelen = 27 + (size_t)nseg + body;
        CHECK(off + pagelen <= s->len);
        if (off + pagelen > s->len) break;
        CHECK(le(h + 14, 4) == (serialno & 0xffffffffUL));
        CHECK(le(h + 18, 4) == (unsigned long)page);
        CHECK((h[5] & 2) == (page == 0 ? 2 : 0)); /* beginning of stream */
        CHECK((h[5] & 1) == 0);                   /* no packet continues a page */
        copy = (unsigned char *)malloc(pagelen);
        memcpy(copy, h, pagelen);
        memset(copy + 22, 0, 4);
        crc = ogg_crc(copy, pagelen);
        free(copy);
        CHECK(crc == le(h + 22, 4));
        CHECK(le(h + 10, 4) == 0);
        last_granule = le(h + 6, 4);
        if (page < 2) CHECK(last_granule == 0);

        seg_off = off + 27 + (size_t)nseg;
        for (i = 0; i < nseg; i++) {
            memcpy(packet + plen, d + seg_off, h[27 + i]);
            plen += h[27 + i];
            seg_off += h[27 + i];
            if (h[27 + i] < 255) { /* a packet ends in a segment shorter than 255 */
                if (npackets == 0) {
                    CHECK(plen == 19);
                    CHECK(memcmp(packet, "OpusHead", 8) == 0);
                    CHECK(packet[8] == 1);
                    CHECK(packet[9] == channels);
                    preskip = (int)le(packet + 10, 2);
                    CHECK(preskip == lookahead && preskip > 0);
                    CHECK(le(packet + 12, 4) == (unsigned long)rate);
                    CHECK((short)le(packet + 16, 2) == gain);
                    CHECK(packet[18] == 0);
                } else if (npackets == 1) {
                    size_t vendor_len, pos, base;
                    int n;
                    const char *libopus = opus_get_version_string();
                    CHECK(memcmp(packet, "OpusTags", 8) == 0);
                    vendor_len = le(packet + 8, 4);
                    CHECK(vendor_len == strlen(libopus) + strlen(", libopusenc 0.3"));
                    CHECK(memcmp(packet + 12, libopus, strlen(libopus)) == 0);
                    CHECK(memcmp(packet + 12 + strlen(libopus), ", libopusenc 0.3", 16) == 0);
                    pos = 12 + vendor_len;
                    CHECK(le(packet + pos, 4) == (unsigned long)ntags);
                    pos += 4;
                    for (n = 0; n < ntags; n++) {
                        size_t len = le(packet + pos, 4);
                        CHECK(len == strlen(tags[n]));
                        CHECK(memcmp(packet + pos + 4, tags[n], len) == 0);
                        pos += 4 + len;
                    }
                    base = pos;
                    /* The default 512 bytes of padding, rounded up to whole
                     * Ogg segments, all zero. */
                    CHECK(plen >= base + 511);
                    CHECK(plen % 255 == 254);
                    for (; pos < plen; pos++) CHECK(packet[pos] == 0);
                } else {
                    int n = opus_decode(dec, packet, (opus_int32)plen,
                                        decoded + total_samples * channels, 960, 0);
                    CHECK(n == 960);
                    if (n > 0) total_samples += n;
                }
                npackets++;
                plen = 0;
            }
        }
        CHECK(last_granule >= final_granule);
        final_granule = last_granule;
        page++;
        off += pagelen;
    }
    CHECK(off == s->len);
    CHECK(page >= 3);
    CHECK(plen == 0);
    /* The last page ends the stream, at the input's length in 48 kHz samples
     * (rounded up) after the pre-skip. */
    {
        size_t off2 = 0, lastoff = 0;
        while (off2 < s->len) {
            int n = d[off2 + 26], i;
            size_t body = 0;
            for (i = 0; i < n; i++) body += d[off2 + 27 + i];
            lastoff = off2;
            off2 += 27 + (size_t)n + body;
        }
        CHECK((d[lastoff + 5] & 4) == 4); /* end of stream */
    }
    expect_final = (unsigned long)(((long)frames * 48000 + rate - 1) / rate) + (unsigned long)preskip;
    CHECK(final_granule == expect_final);
    /* The packets cover the stream up to less than one frame more. */
    CHECK((unsigned long)total_samples >= final_granule);
    CHECK((unsigned long)total_samples - final_granule < 960);

    /* The decoded audio is the tone: its period, amplitude and, in stereo,
     * the inverted second channel. */
    {
        long from = preskip, to = (long)final_granule;
        long n, crossings = 0, peak = 0;
        int c;
        for (n = from + 1; n < to; n++) {
            if ((decoded[n * channels] > 0) != (decoded[(n - 1) * channels] > 0)) crossings++;
            if (labs(decoded[n * channels]) > peak) peak = labs(decoded[n * channels]);
        }
        {
            long expect = 2L * TONE * (to - from) / 48000;
            CHECK(crossings >= expect - 4 && crossings <= expect + 4);
        }
        CHECK(peak > 12000 && peak < 20000);
        for (c = 1; c < channels; c++) {
            double dot = 0, e0 = 0;
            for (n = from; n < to; n++) {
                dot += (double)decoded[n * channels] * decoded[n * channels + c];
                e0 += (double)decoded[n * channels] * decoded[n * channels];
            }
            CHECK(dot < 0 && -dot > e0 / 2); /* the second channel is the inverse */
        }
    }
    opus_decoder_destroy(dec);
}

static void test_encode(int rate, int channels, long frames, int serialno, int gain) {
    struct sink s;
    OggOpusComments *comments = ope_comments_create();
    const char *tags[2];
    memset(&s, 0, sizeof(s));
    tags[0] = "ARTIST=cabin";
    tags[1] = "TITLE=sine";
    CHECK(comments != NULL);
    CHECK(ope_comments_add(comments, "ARTIST", "cabin") == OPE_OK);
    CHECK(ope_comments_add_string(comments, "TITLE=sine") == OPE_OK);
    encode(&s, comments, rate, channels, frames, serialno, gain);
    ope_comments_destroy(comments);
    check_stream(&s, rate, channels, frames, (unsigned long)serialno, gain, tags, 2);
    free(s.data);
}

static void test_errors(void) {
    struct sink s;
    OggOpusComments *comments = ope_comments_create();
    OggOpusEnc *enc;
    opus_int16 pcm[960 * 2];
    int err = 0, value = 0;

    CHECK(strcmp(ope_get_version_string(), "libopusenc 0.3") == 0);
    CHECK(ope_get_abi_version() == 0);
    CHECK(OPE_API_VERSION == 0);

    CHECK(strcmp(ope_strerror(OPE_OK), "success") == 0);
    CHECK(strcmp(ope_strerror(OPE_BAD_ARG), "invalid argument") == 0);
    CHECK(strcmp(ope_strerror(OPE_ALLOC_FAIL), "memory allocation failed") == 0);
    CHECK(strcmp(ope_strerror(OPE_CANNOT_OPEN), "cannot open file") == 0);
    CHECK(strcmp(ope_strerror(OPE_TOO_LATE), "call cannot be made at this point") == 0);
    CHECK(strcmp(ope_strerror(OPE_INVALID_PICTURE), "invalid picture file") == 0);
    CHECK(strcmp(ope_strerror(OPE_WRITE_FAIL), "write failed") == 0);
    CHECK(strcmp(ope_strerror(OPE_CLOSE_FAIL), "close failed") == 0);
    CHECK(strcmp(ope_strerror(-1000), "unknown error") == 0);

    memset(&s, 0, sizeof(s));
    CHECK(ope_comments_add(comments, "A=B", "x") == OPE_BAD_ARG);
    CHECK(ope_comments_add(comments, NULL, "x") == OPE_BAD_ARG);
    CHECK(ope_comments_add_string(comments, "no separator") == OPE_BAD_ARG);
    CHECK(ope_comments_add_picture_from_memory(comments, "not an image", 12, 3, "") ==
          OPE_INVALID_PICTURE);

    enc = ope_encoder_create_callbacks(&callbacks, &s, comments, 48000, 0, 0, &err);
    CHECK(enc == NULL && err == OPE_BAD_ARG);
    enc = ope_encoder_create_callbacks(&callbacks, &s, comments, 0, 2, 0, &err);
    CHECK(enc == NULL && err == OPE_BAD_ARG);
    enc = ope_encoder_create_callbacks(&callbacks, &s, comments, 48000, 3, 0, &err);
    CHECK(enc == NULL && err == OPE_UNIMPLEMENTED); /* family 0 is mono or stereo */

    /* A failing write callback is reported, and stays reported. */
    s.fail_writes = 1;
    enc = ope_encoder_create_callbacks(&callbacks, &s, comments, 48000, 2, 0, &err);
    CHECK(enc != NULL && err == OPE_OK);
    memset(pcm, 0, sizeof(pcm));
    ope_encoder_write(enc, pcm, 960);
    CHECK(ope_encoder_drain(enc) == OPE_WRITE_FAIL);
    CHECK(ope_encoder_write(enc, pcm, 960) == OPE_WRITE_FAIL);
    ope_encoder_destroy(enc);

    /* Options read back, and cannot change once the header is out. */
    s.fail_writes = 0;
    enc = ope_encoder_create_callbacks(&callbacks, &s, comments, 48000, 2, 0, &err);
    CHECK(enc != NULL && err == OPE_OK);
    CHECK(ope_encoder_ctl(enc, OPE_GET_DECISION_DELAY(&value)) == OPE_OK && value == 96000);
    CHECK(ope_encoder_ctl(enc, OPE_GET_COMMENT_PADDING(&value)) == OPE_OK && value == 512);
    CHECK(ope_encoder_ctl(enc, OPE_SET_COMMENT_PADDING(0)) == OPE_OK);
    CHECK(ope_encoder_ctl(enc, OPE_GET_COMMENT_PADDING(&value)) == OPE_OK && value == 0);
    CHECK(ope_encoder_ctl(enc, OPE_SET_SERIALNO(77)) == OPE_OK);
    CHECK(ope_encoder_ctl(enc, OPE_GET_SERIALNO(&value)) == OPE_OK && value == 77);
    CHECK(ope_encoder_ctl(enc, OPE_GET_NB_STREAMS(&value)) == OPE_OK && value == 1);
    CHECK(ope_encoder_ctl(enc, OPE_GET_NB_COUPLED_STREAMS(&value)) == OPE_OK && value == 1);
    CHECK(ope_encoder_ctl(enc, 99999) == OPE_UNIMPLEMENTED);
    CHECK(ope_encoder_flush_header(enc) == OPE_OK);
    CHECK(ope_encoder_ctl(enc, OPE_SET_SERIALNO(78)) == OPE_OK); /* still open */
    CHECK(ope_encoder_write(enc, pcm, 960) == OPE_OK);
    CHECK(ope_encoder_ctl(enc, OPE_SET_SERIALNO(79)) == OPE_TOO_LATE);
    CHECK(ope_encoder_flush_header(enc) == OPE_TOO_LATE);
    CHECK(ope_encoder_drain(enc) == OPE_OK);
    CHECK(ope_encoder_drain(enc) == OPE_TOO_LATE);
    ope_encoder_destroy(enc);
    free(s.data);
    ope_comments_destroy(comments);
}

int main(void) {
    test_encode(48000, 2, 24000, 1234567, 256);
    test_encode(44100, 1, 22051, 0x7fffffff, -512);
    test_errors();
    if (failures) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("ok");
    return 0;
}
