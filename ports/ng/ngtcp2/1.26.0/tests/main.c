#include <ngtcp2/ngtcp2.h>

#include <string.h>

int main(void) {
    /* initial_max_data (0x04) followed by its length and an eight-byte QUIC varint. */
    const uint8_t expected[] = {0x04, 0x08, 0xc1, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    uint8_t wire[sizeof expected];
    ngtcp2_transport_params sent, received;
    ngtcp2_transport_params_default(&sent);
    sent.initial_max_data = 0x0102030405060708ULL;

    if (ngtcp2_transport_params_encode(wire, sizeof wire, &sent) != sizeof wire ||
        memcmp(wire, expected, sizeof wire) != 0)
        return 1;
    if (ngtcp2_transport_params_decode(&received, wire, sizeof wire) != 0 ||
        received.initial_max_data != sent.initial_max_data)
        return 2;
    if (ngtcp2_transport_params_decode(&received, wire, sizeof wire - 1) !=
        NGTCP2_ERR_MALFORMED_TRANSPORT_PARAM)
        return 3;
    return 0;
}
