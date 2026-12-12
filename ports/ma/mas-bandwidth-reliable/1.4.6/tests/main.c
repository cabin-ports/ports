#include <reliable.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      printf("%s:%d: check failed: %s\n", __FILE__, __LINE__, #cond);    \
      return 1;                                                          \
    }                                                                    \
  } while (0)

struct side {
  struct reliable_endpoint_t *endpoint;
  struct side *peer;
  int received;
  uint16_t sequence;
  int bytes;
  uint8_t data[4096];
  int last_bytes;
  uint8_t last[4096];
};

static void transmit(void *context, uint64_t id, uint16_t sequence,
                     uint8_t *packet, int bytes) {
  struct side *self = (struct side *)context;
  (void)id;
  (void)sequence;
  memcpy(self->last, packet, (size_t)bytes);
  self->last_bytes = bytes;
  reliable_endpoint_receive_packet(self->peer->endpoint, packet, bytes);
}

static int process(void *context, uint64_t id, uint16_t sequence,
                   uint8_t *packet, int bytes) {
  struct side *self = (struct side *)context;
  (void)id;
  self->received++;
  self->sequence = sequence;
  self->bytes = bytes;
  memcpy(self->data, packet, (size_t)bytes);
  return 1;
}

int main(void) {
  struct side a, b;
  struct reliable_config_t config;
  uint8_t payload[4096];
  uint8_t small[4] = {1, 2, 3, 4};
  const uint64_t *ca, *cb;
  const uint16_t *acks;
  int num_acks, i;
  float sent, received, acked;

  memset(&a, 0, sizeof a);
  memset(&b, 0, sizeof b);
  a.peer = &b;
  b.peer = &a;

  CHECK(reliable_init() == RELIABLE_OK);
  reliable_default_config(&config);
  config.max_packet_size = 4096;
  config.fragment_above = 1200;
  config.fragment_size = 1024;
  config.max_fragments = 4;
  config.transmit_packet_function = transmit;
  config.process_packet_function = process;
  config.context = &a;
  a.endpoint = reliable_endpoint_create(&config, 0.0);
  config.context = &b;
  b.endpoint = reliable_endpoint_create(&config, 0.0);
  CHECK(a.endpoint != NULL && b.endpoint != NULL);
  ca = reliable_endpoint_counters(a.endpoint);
  cb = reliable_endpoint_counters(b.endpoint);

  /* One small packet, then its ack coming back on a reply. */
  CHECK(reliable_endpoint_next_packet_sequence(a.endpoint) == 0);
  reliable_endpoint_send_packet(a.endpoint, small, 4);
  CHECK(b.received == 1 && b.sequence == 0 && b.bytes == 4);
  CHECK(memcmp(b.data, small, 4) == 0);
  CHECK(reliable_endpoint_next_packet_sequence(a.endpoint) == 1);
  CHECK(ca[RELIABLE_ENDPOINT_COUNTER_NUM_PACKETS_SENT] == 1);
  CHECK(cb[RELIABLE_ENDPOINT_COUNTER_NUM_PACKETS_RECEIVED] == 1);
  reliable_endpoint_send_packet(b.endpoint, small, 4);
  acks = reliable_endpoint_get_acks(a.endpoint, &num_acks);
  CHECK(num_acks == 1 && acks[0] == 0);
  CHECK(ca[RELIABLE_ENDPOINT_COUNTER_NUM_PACKETS_ACKED] == 1);
  reliable_endpoint_clear_acks(a.endpoint);
  reliable_endpoint_get_acks(a.endpoint, &num_acks);
  CHECK(num_acks == 0);

  /* A packet above fragment_above travels as 3 fragments and is reassembled. */
  for (i = 0; i < 3000; i++) payload[i] = (uint8_t)(i * 7 + 3);
  reliable_endpoint_send_packet(a.endpoint, payload, 3000);
  CHECK(b.received == 2 && b.sequence == 1 && b.bytes == 3000);
  CHECK(memcmp(b.data, payload, 3000) == 0);
  CHECK(ca[RELIABLE_ENDPOINT_COUNTER_NUM_FRAGMENTS_SENT] == 3);
  CHECK(cb[RELIABLE_ENDPOINT_COUNTER_NUM_FRAGMENTS_RECEIVED] == 3);
  CHECK(cb[RELIABLE_ENDPOINT_COUNTER_NUM_PACKETS_RECEIVED] == 2);

  /* Replaying the last datagram is rejected as a duplicate. */
  reliable_endpoint_send_packet(a.endpoint, small, 4);
  CHECK(b.received == 3);
  reliable_endpoint_receive_packet(b.endpoint, a.last, a.last_bytes);
  CHECK(b.received == 3);
  CHECK(cb[RELIABLE_ENDPOINT_COUNTER_NUM_PACKETS_DUPLICATE] == 1);

  /* Round trips of 125 ms and 375 ms give exact rtt statistics. */
  reliable_endpoint_reset(a.endpoint);
  reliable_endpoint_reset(b.endpoint);
  reliable_endpoint_update(a.endpoint, 1.0);
  reliable_endpoint_send_packet(a.endpoint, small, 4);
  reliable_endpoint_update(a.endpoint, 1.125);
  reliable_endpoint_send_packet(b.endpoint, small, 4);
  reliable_endpoint_send_packet(a.endpoint, small, 4);
  reliable_endpoint_update(a.endpoint, 1.5);
  reliable_endpoint_send_packet(b.endpoint, small, 4);
  reliable_endpoint_update(a.endpoint, 1.5);
  CHECK(reliable_endpoint_rtt_min(a.endpoint) == 125.0f);
  CHECK(reliable_endpoint_rtt_max(a.endpoint) == 375.0f);
  CHECK(reliable_endpoint_rtt_avg(a.endpoint) == 250.0f);
  CHECK(reliable_endpoint_jitter_avg_vs_min_rtt(a.endpoint) == 125.0f);
  CHECK(reliable_endpoint_jitter_max_vs_min_rtt(a.endpoint) == 250.0f);
  CHECK(reliable_endpoint_jitter_stddev_vs_avg_rtt(a.endpoint) == 125.0f);
  CHECK(reliable_endpoint_rtt(a.endpoint) > 125.0f);
  reliable_endpoint_bandwidth(a.endpoint, &sent, &received, &acked);
  CHECK(sent >= 0.0f && received >= 0.0f && acked >= 0.0f);

  reliable_endpoint_destroy(a.endpoint);
  reliable_endpoint_destroy(b.endpoint);
  reliable_term();
  printf("ok\n");
  return 0;
}
