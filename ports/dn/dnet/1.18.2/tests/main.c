/* Parses and prints IPv4, Ethernet and IPv6 addresses, derives IPv4 and IPv6
 * network and IPv4 broadcast addresses, checksums an IPv4 header whose
 * checksum is b861, draws from a seeded generator and from a system-seeded
 * one, and lists the network interfaces, which include a loopback interface
 * with 127.0.0.1.  The checksum and the seeded values were computed
 * independently (RFC 1071's sum; a model of rand.c's arcfour-based
 * generator). */
#include <dnet.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                \
    }                                                            \
  } while (0)

static void test_ipv4(void) {
  struct addr a, net, bcast;
  char buf[64];

  CHECK(addr_pton("192.168.1.10/24", &a) == 0);
  CHECK(a.addr_type == ADDR_TYPE_IP);
  CHECK(a.addr_bits == 24);
  CHECK(a.addr_ip == htonl(0xc0a8010a));
  CHECK(strcmp(addr_ntoa(&a), "192.168.1.10/24") == 0);

  CHECK(addr_net(&a, &net) == 0);
  CHECK(net.addr_bits == IP_ADDR_BITS);
  CHECK(strcmp(addr_ntop(&net, buf, sizeof buf), "192.168.1.0") == 0);
  CHECK(addr_bcast(&a, &bcast) == 0);
  CHECK(strcmp(addr_ntop(&bcast, buf, sizeof buf), "192.168.1.255") == 0);

  CHECK(addr_pton("1.2.3.256", &a) < 0);
  CHECK(addr_pton("1.2.3.4/33", &a) < 0);
}

static void test_eth(void) {
  struct addr e;

  CHECK(addr_pton("00:11:22:33:44:55", &e) == 0);
  CHECK(e.addr_type == ADDR_TYPE_ETH);
  CHECK(e.addr_bits == ETH_ADDR_BITS);
  CHECK(memcmp(&e.addr_eth, "\x00\x11\x22\x33\x44\x55", ETH_ADDR_LEN) == 0);
  CHECK(strcmp(addr_ntoa(&e), "00:11:22:33:44:55") == 0);
}

static void test_ipv6(void) {
  struct addr a, net;

  CHECK(addr_pton("fe80::1", &a) == 0);
  CHECK(a.addr_type == ADDR_TYPE_IP6);
  CHECK(a.addr_bits == IP6_ADDR_BITS);
  CHECK(memcmp(&a.addr_ip6,
               "\xfe\x80\x00\x00\x00\x00\x00\x00"
               "\x00\x00\x00\x00\x00\x00\x00\x01",
               IP6_ADDR_LEN) == 0);
  CHECK(strcmp(addr_ntoa(&a), "fe80::1") == 0);

  CHECK(addr_pton("cafe:babe::dead:beef", &a) == 0);
  a.addr_bits = 20;
  CHECK(addr_net(&a, &net) == 0);
  CHECK(strcmp(addr_ntoa(&net), "cafe:b000::") == 0);
}

static void test_ip_checksum(void) {
  static const unsigned char expected[IP_HDR_LEN] = {
      0x45, 0x00, 0x00, 0x73, 0x00, 0x00, 0x40, 0x00, 0x40, 0x11,
      0xb8, 0x61, 0xc0, 0xa8, 0x00, 0x01, 0xc0, 0xa8, 0x00, 0xc7};
  union {
    struct ip_hdr ip;
    unsigned char bytes[IP_HDR_LEN];
  } hdr;

  memset(&hdr, 0, sizeof hdr);
  ip_pack_hdr(&hdr.ip, 0, 0x73, 0, IP_DF, 64, IP_PROTO_UDP,
              htonl(0xc0a80001), htonl(0xc0a800c7));
  ip_checksum(&hdr.ip, IP_HDR_LEN);
  CHECK(hdr.ip.ip_sum == htons(0xb861));
  CHECK(memcmp(hdr.bytes, expected, IP_HDR_LEN) == 0);
}

static void test_rand(void) {
  unsigned char buf[16], other[16];
  rand_t *r = rand_open();

  CHECK(r != NULL);
  if (r == NULL)
    return;
  CHECK(rand_get(r, buf, sizeof buf) == 0);
  CHECK(rand_get(r, other, sizeof other) == 0);
  CHECK(memcmp(buf, other, sizeof buf) != 0);

  CHECK(rand_set(r, "libdnet", 7) == 0);
  CHECK(rand_uint32(r) == 0xc5db3ebeU);
  CHECK(rand_get(r, buf, 8) == 0);
  CHECK(memcmp(buf, "\x2b\xa3\xeb\x73\x41\x70\x45\x6e", 8) == 0);
  CHECK(rand_close(r) == NULL);
}

struct intf_count {
  int all;
  int loopback;
};

static int count_intf(const struct intf_entry *entry, void *arg) {
  struct intf_count *count = (struct intf_count *)arg;

  count->all++;
  if ((entry->intf_flags & INTF_FLAG_LOOPBACK) != 0 &&
      entry->intf_addr.addr_type == ADDR_TYPE_IP &&
      entry->intf_addr.addr_ip == htonl(0x7f000001))
    count->loopback++;
  return 0;
}

static void test_intf(void) {
  struct intf_count count = {0, 0};
  intf_t *intf = intf_open();

  CHECK(intf != NULL);
  if (intf == NULL)
    return;
  CHECK(intf_loop(intf, count_intf, &count) == 0);
  CHECK(count.all > 0);
  CHECK(count.loopback == 1);
  CHECK(intf_close(intf) == NULL);
}

int main(void) {
  test_ipv4();
  test_eth();
  test_ipv6();
  test_ip_checksum();
  test_rand();
  test_intf();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("dnet C consumer: ok");
  return 0;
}
