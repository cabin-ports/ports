#include <enet/enet.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                     \
      exit(1);                                                            \
    }                                                                     \
  } while (0)

static unsigned long allocations;
static unsigned long releases;

static void *ENET_CALLBACK counting_malloc(size_t size) {
  ++allocations;
  return malloc(size);
}

static void ENET_CALLBACK counting_free(void *memory) {
  if (memory != NULL) ++releases;
  free(memory);
}

static void test_version(void) {
  CHECK(ENET_VERSION == ENET_VERSION_CREATE(1, 3, 18));
  CHECK(enet_linked_version() == 0x010312u);
  CHECK(ENET_VERSION_GET_MINOR(enet_linked_version()) == 3);
}

static void test_crc32(void) {
  char digits[] = "123456789";
  ENetBuffer buffers[2];
  buffers[0].data = digits;
  buffers[0].dataLength = 4;
  buffers[1].data = digits + 4;
  buffers[1].dataLength = 5;
  /* The CRC-32 check value; enet_crc32 returns it in network order. */
  CHECK(ENET_NET_TO_HOST_32(enet_crc32(buffers, 2)) == 0xCBF43926u);
  CHECK(ENET_NET_TO_HOST_32(enet_crc32(buffers, 1)) == 0x9BE3E0A3u);
}

static void test_address(void) {
  ENetAddress address;
  char text[16];
  address.port = 0;
  CHECK(enet_address_set_host_ip(&address, "127.0.0.1") == 0);
  CHECK(ENET_NET_TO_HOST_32(address.host) == 0x7F000001u);
  CHECK(enet_address_get_host_ip(&address, text, sizeof text) == 0);
  CHECK(strcmp(text, "127.0.0.1") == 0);
  CHECK(enet_address_get_host_ip(&address, text, 5) < 0);
  CHECK(enet_address_set_host_ip(&address, "192.168.10.200") == 0);
  CHECK(ENET_NET_TO_HOST_32(address.host) == 0xC0A80AC8u);
  CHECK(enet_address_set_host_ip(&address, "256.0.0.1") < 0);
}

static void test_packet(void) {
  ENetPacket *packet =
      enet_packet_create("hello world", 11, ENET_PACKET_FLAG_RELIABLE);
  CHECK(packet != NULL);
  CHECK(packet->dataLength == 11);
  CHECK(packet->flags == ENET_PACKET_FLAG_RELIABLE);
  CHECK(packet->referenceCount == 0);
  CHECK(memcmp(packet->data, "hello world", 11) == 0);
  CHECK(enet_packet_resize(packet, 5) == 0);
  CHECK(packet->dataLength == 5);
  CHECK(enet_packet_resize(packet, 4096) == 0);
  CHECK(packet->dataLength == 4096);
  CHECK(memcmp(packet->data, "hello", 5) == 0);
  enet_packet_destroy(packet);
}

static void test_range_coder(void) {
  enet_uint8 input[1000], packed[1000], unpacked[1100];
  ENetBuffer buffer;
  size_t packedLength, i;
  void *coder = enet_range_coder_create();
  CHECK(coder != NULL);
  for (i = 0; i < sizeof input; ++i) input[i] = (enet_uint8)"enet!"[i % 5];
  buffer.data = input;
  buffer.dataLength = sizeof input;
  packedLength = enet_range_coder_compress(coder, &buffer, 1, sizeof input,
                                           packed, sizeof packed);
  CHECK(packedLength > 0 && packedLength < sizeof input / 4);
  CHECK(enet_range_coder_decompress(coder, packed, packedLength, unpacked,
                                    sizeof unpacked) == sizeof input);
  CHECK(memcmp(unpacked, input, sizeof input) == 0);
  enet_range_coder_destroy(coder);
}

/* Host and peer setup only: sending would need a network. */
static void test_host_connect(void) {
  ENetAddress server;
  ENetHost *host;
  ENetPeer *peer;
  ENetPacket *packet;
  host = enet_host_create(NULL, 1, 2, 0, 0);
  CHECK(host != NULL);
  CHECK(host->peerCount == 1);
  CHECK(host->channelLimit == 2);
  CHECK(enet_host_compress_with_range_coder(host) == 0);
  CHECK(host->compressor.context != NULL);
  CHECK(enet_address_set_host_ip(&server, "127.0.0.1") == 0);
  server.port = 7777;
  peer = enet_host_connect(host, &server, 2, 42);
  CHECK(peer != NULL);
  CHECK(peer->state == ENET_PEER_STATE_CONNECTING);
  CHECK(peer->channelCount == 2);
  CHECK(peer->address.port == 7777);
  CHECK(peer->mtu == ENET_HOST_DEFAULT_MTU);
  CHECK(enet_list_size(&peer->outgoingCommands) == 1);
  CHECK(enet_host_connect(host, &server, 2, 0) == NULL);
  packet = enet_packet_create("x", 1, ENET_PACKET_FLAG_RELIABLE);
  CHECK(packet != NULL);
  CHECK(enet_peer_send(peer, 0, packet) < 0);
  enet_packet_destroy(packet);
  enet_peer_reset(peer);
  CHECK(peer->state == ENET_PEER_STATE_DISCONNECTED);
  CHECK(enet_list_empty(&peer->outgoingCommands));
  enet_host_destroy(host);
}

int main(void) {
  ENetCallbacks callbacks;
  CHECK(enet_initialize() == 0);
  test_version();
  test_crc32();
  test_address();
  test_packet();
  enet_deinitialize();

  memset(&callbacks, 0, sizeof callbacks);
  callbacks.malloc = counting_malloc;
  CHECK(enet_initialize_with_callbacks(ENET_VERSION, &callbacks) < 0);
  callbacks.free = counting_free;
  CHECK(enet_initialize_with_callbacks(ENET_VERSION_CREATE(1, 2, 5),
                                       &callbacks) < 0);
  CHECK(enet_initialize_with_callbacks(ENET_VERSION, &callbacks) == 0);
  test_packet();
  /* Create, grow (one new block, one freed) and destroy. */
  CHECK(allocations == 3 && releases == 3);
  test_range_coder();
  test_host_connect();
  CHECK(allocations > 3 && allocations == releases);
  enet_deinitialize();
  puts("enet C consumer: ok");
  return 0;
}
