#include <pbtools.h>
#include <cstring>

extern "C" void encode(pbtools_encoder_t *encoder, void *) {
    pbtools_encoder_write_uint32(encoder, 16, UINT32_MAX);
}

int main() {
    const uint8_t expected[] = {0x80, 0x01, 0xff, 0xff, 0xff, 0xff, 0x0f};
    uint8_t encoded[16] = {};
    pbtools_message_base_t msg{};
    const int size = pbtools_message_encode(&msg, encoded, sizeof encoded, encode);
    if (size != sizeof expected || std::memcmp(encoded, expected, sizeof expected) != 0)
        return 1;

    pbtools_decoder_t decoder{encoded, size, 0, nullptr};
    int wire;
    if (pbtools_decoder_read_tag(&decoder, &wire) != 16 || wire != PBTOOLS_WIRE_TYPE_VARINT)
        return 2;
    if (pbtools_decoder_read_uint32(&decoder, wire) != UINT32_MAX || decoder.pos != size)
        return 3;
    return 0;
}
