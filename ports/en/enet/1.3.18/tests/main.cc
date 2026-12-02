#include <enet/enet.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,        \
                   __LINE__, #cond);                                      \
      std::exit(1);                                                       \
    }                                                                     \
  } while (0)

static unsigned long allocations = 0;
static unsigned long releases = 0;

extern "C" {
static void *ENET_CALLBACK counting_malloc(size_t size) {
  ++allocations;
  return std::malloc(size);
}

static void ENET_CALLBACK counting_free(void *memory) {
  if (memory != 0) ++releases;
  std::free(memory);
}
}

namespace {

std::string host_ip(const ENetAddress &address) {
  char text[16];
  CHECK(enet_address_get_host_ip(&address, text, sizeof text) == 0);
  return text;
}

void test_version() {
  CHECK(ENET_VERSION_GET_MAJOR(ENET_VERSION) == 1);
  CHECK(ENET_VERSION_GET_PATCH(ENET_VERSION) == 18);
  CHECK(enet_linked_version() == ENET_VERSION_CREATE(1, 3, 18));
}

void test_crc32() {
  std::string digits = "123456789";
  ENetBuffer buffer;
  buffer.data = &digits[0];
  buffer.dataLength = digits.size();
  // The CRC-32 check value; enet_crc32 returns it in network order.
  CHECK(ENET_NET_TO_HOST_32(enet_crc32(&buffer, 1)) == 0xCBF43926u);
}

void test_address() {
  ENetAddress address;
  address.port = 0;
  CHECK(enet_address_set_host_ip(&address, "127.0.0.1") == 0);
  CHECK(ENET_NET_TO_HOST_32(address.host) == 0x7F000001u);
  CHECK(host_ip(address) == "127.0.0.1");
  address.host = ENET_HOST_TO_NET_32(0x0A000102u);
  CHECK(host_ip(address) == "10.0.1.2");
  CHECK(enet_address_set_host_ip(&address, "1.2.3.400") < 0);
}

void test_packet() {
  const std::string text = "reliable payload";
  ENetPacket *packet = enet_packet_create(text.data(), text.size(),
                                          ENET_PACKET_FLAG_UNSEQUENCED);
  CHECK(packet != 0);
  CHECK(packet->dataLength == text.size());
  CHECK(packet->flags == ENET_PACKET_FLAG_UNSEQUENCED);
  CHECK(std::string(reinterpret_cast<char *>(packet->data),
                    packet->dataLength) == text);
  CHECK(enet_packet_resize(packet, 8) == 0);
  CHECK(packet->dataLength == 8);
  CHECK(enet_packet_resize(packet, 1024) == 0);
  CHECK(packet->dataLength == 1024);
  CHECK(std::memcmp(packet->data, "reliable", 8) == 0);
  enet_packet_destroy(packet);
}

void test_range_coder() {
  std::vector<enet_uint8> input(2048);
  for (std::size_t i = 0; i < input.size(); ++i)
    input[i] = static_cast<enet_uint8>(i % 7 == 0 ? 'x' : 'a' + i % 3);
  std::vector<enet_uint8> packed(input.size());
  std::vector<enet_uint8> unpacked(input.size() + 64);
  ENetBuffer buffer;
  buffer.data = &input[0];
  buffer.dataLength = input.size();
  void *coder = enet_range_coder_create();
  CHECK(coder != 0);
  std::size_t packedLength = enet_range_coder_compress(
      coder, &buffer, 1, input.size(), &packed[0], packed.size());
  CHECK(packedLength > 0 && packedLength < input.size() / 4);
  CHECK(enet_range_coder_decompress(coder, &packed[0], packedLength,
                                    &unpacked[0], unpacked.size()) ==
        input.size());
  CHECK(std::equal(input.begin(), input.end(), unpacked.begin()));
  enet_range_coder_destroy(coder);
}

// Host and peer setup only: sending would need a network.
void test_host_connect() {
  ENetHost *host = enet_host_create(0, 2, 3, 0, 0);
  CHECK(host != 0);
  CHECK(host->peerCount == 2);
  CHECK(host->channelLimit == 3);
  ENetAddress server;
  CHECK(enet_address_set_host_ip(&server, "127.0.0.1") == 0);
  server.port = 9999;
  ENetPeer *first = enet_host_connect(host, &server, 3, 0);
  ENetPeer *second = enet_host_connect(host, &server, 1, 0);
  CHECK(first != 0 && second != 0 && first != second);
  CHECK(first->state == ENET_PEER_STATE_CONNECTING);
  CHECK(first->channelCount == 3 && second->channelCount == 1);
  CHECK(enet_list_size(&second->outgoingCommands) == 1);
  CHECK(enet_host_connect(host, &server, 1, 0) == 0);
  enet_host_bandwidth_limit(host, 1000, 2000);
  CHECK(host->incomingBandwidth == 1000 && host->outgoingBandwidth == 2000);
  enet_peer_reset(first);
  CHECK(first->state == ENET_PEER_STATE_DISCONNECTED);
  CHECK(enet_list_empty(&first->outgoingCommands));
  CHECK(enet_host_connect(host, &server, 2, 0) == first);
  enet_host_destroy(host);
}

}  // namespace

int main() {
  CHECK(enet_initialize() == 0);
  test_version();
  test_crc32();
  test_address();
  enet_deinitialize();

  ENetCallbacks callbacks;
  std::memset(&callbacks, 0, sizeof callbacks);
  callbacks.malloc = counting_malloc;
  callbacks.free = counting_free;
  CHECK(enet_initialize_with_callbacks(ENET_VERSION, &callbacks) == 0);
  test_packet();
  // Create, grow (one new block, one freed) and destroy.
  CHECK(allocations == 3 && releases == 3);
  test_range_coder();
  test_host_connect();
  CHECK(allocations > 3 && allocations == releases);
  enet_deinitialize();
  std::puts("enet C++ consumer: ok");
  return 0;
}
