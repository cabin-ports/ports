/* Streams a gzip member through deflate and inflate in small pieces, and
   checks that inflate reports a damaged checksum. */
#include <string.h>
#include <zlib.h>

static unsigned char text[5000], packed[6000], unpacked[sizeof text];

static int compress_gzip(uLong* length) {
    z_stream stream;
    int status = Z_OK;
    memset(&stream, 0, sizeof stream);
    if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, 15 + 16, 8, Z_DEFAULT_STRATEGY) !=
        Z_OK) {
        return 0;
    }
    stream.next_in = text;
    stream.next_out = packed;
    while (status == Z_OK && stream.total_out < sizeof packed) {
        if (stream.avail_in == 0 && stream.total_in < sizeof text) stream.avail_in = 100;
        stream.avail_out = 7;
        status = deflate(&stream, stream.total_in + stream.avail_in == sizeof text ? Z_FINISH
                                                                                   : Z_NO_FLUSH);
    }
    *length = stream.total_out;
    return deflateEnd(&stream) == Z_OK && status == Z_STREAM_END;
}

static int decompress_gzip(uLong length) {
    z_stream stream;
    int status = Z_OK;
    memset(&stream, 0, sizeof stream);
    if (inflateInit2(&stream, 15 + 16) != Z_OK) return Z_ERRNO;
    stream.next_in = packed;
    stream.next_out = unpacked;
    stream.avail_out = sizeof unpacked;
    while (status == Z_OK && stream.total_in < length) {
        stream.avail_in = 1;
        status = inflate(&stream, Z_NO_FLUSH);
    }
    inflateEnd(&stream);
    return status;
}

int main(void) {
    uLong length;
    size_t i;
    for (i = 0; i < sizeof text; i++) text[i] = (unsigned char)(i % 251 ^ i / 97);
    if (!compress_gzip(&length) || packed[0] != 0x1f || packed[1] != 0x8b) return 1;
    if (decompress_gzip(length) != Z_STREAM_END || memcmp(text, unpacked, sizeof text) != 0) {
        return 2;
    }
    /* The member ends in the CRC-32 and the length, four bytes each. */
    packed[length - 8] ^= 1;
    return decompress_gzip(length) == Z_DATA_ERROR ? 0 : 3;
}
