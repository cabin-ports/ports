#include <pbtools.h>
#include <string.h>

struct message {
    struct pbtools_message_base_t base;
    uint32_t value;
};

static void encode(struct pbtools_encoder_t *encoder, void *self) {
    const struct message *msg = self;
    pbtools_encoder_write_uint32(encoder, 1, msg->value);
}

static void decode(struct pbtools_decoder_t *decoder, void *self) {
    struct message *msg = self;
    int wire;
    if (pbtools_decoder_read_tag(decoder, &wire) == 1 && wire == PBTOOLS_WIRE_TYPE_VARINT)
        msg->value = pbtools_decoder_read_uint32(decoder, wire);
}

int main(void) {
    const uint8_t expected[] = {0x08, 0x96, 0x01};
    uint8_t encoded[8] = {0};
    struct message msg = {{NULL}, 150};
    int size = pbtools_message_encode(&msg.base, encoded, sizeof encoded, encode);
    if (size != sizeof expected || memcmp(encoded, expected, sizeof expected) != 0)
        return 1;

    msg.value = 0;
    if (pbtools_message_decode(&msg.base, encoded, sizeof expected, decode) != size)
        return 2;
    if (msg.value != 150)
        return 3;
    return 0;
}
