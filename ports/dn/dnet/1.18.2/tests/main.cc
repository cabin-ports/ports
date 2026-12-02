// Parses and prints IPv4, Ethernet and IPv4-mapped IPv6 addresses, derives
// network and broadcast addresses, checksums an IPv4 header whose checksum
// is b1e6, draws from a seeded generator and from a system-seeded one, and
// lists the network interfaces, which include a loopback interface with
// 127.0.0.1.  The checksum and the seeded values were computed independently
// (RFC 1071's sum; a model of rand.c's arcfour-based generator).
#include <dnet.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void check(bool ok, int line, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

std::string text(const addr &a) {
  char buf[64];
  return addr_ntop(&a, buf, sizeof buf) != NULL ? std::string(buf)
                                                : std::string("(error)");
}

void test_ipv4() {
  addr a, net, bcast;

  CHECK(addr_pton("10.1.2.3/29", &a) == 0);
  CHECK(a.addr_type == ADDR_TYPE_IP);
  CHECK(a.addr_bits == 29);
  CHECK(a.addr_ip == htonl(0x0a010203));
  CHECK(std::string(addr_ntoa(&a)) == "10.1.2.3/29");

  CHECK(addr_net(&a, &net) == 0);
  CHECK(text(net) == "10.1.2.0");
  CHECK(addr_bcast(&a, &bcast) == 0);
  CHECK(bcast.addr_bits == IP_ADDR_BITS);
  CHECK(text(bcast) == "10.1.2.7");
}

void test_eth() {
  addr e, bcast;

  CHECK(addr_pton("0:d:e:a:d:0", &e) == 0);
  CHECK(e.addr_type == ADDR_TYPE_ETH);
  CHECK(e.addr_bits == ETH_ADDR_BITS);
  CHECK(std::memcmp(&e.addr_eth, "\x00\x0d\x0e\x0a\x0d\x00", ETH_ADDR_LEN) ==
        0);
  CHECK(text(e) == "00:0d:0e:0a:0d:00");
  CHECK(addr_bcast(&e, &bcast) == 0);
  CHECK(text(bcast) == "ff:ff:ff:ff:ff:ff");
}

void test_ipv6() {
  addr a, b;

  CHECK(addr_pton("::ffff:1.2.3.4", &a) == 0);
  CHECK(a.addr_type == ADDR_TYPE_IP6);
  CHECK(a.addr_bits == IP6_ADDR_BITS);
  CHECK(std::memcmp(&a.addr_ip6,
                    "\x00\x00\x00\x00\x00\x00\x00\x00"
                    "\x00\x00\xff\xff\x01\x02\x03\x04",
                    IP6_ADDR_LEN) == 0);
  CHECK(text(a) == "::ffff:1.2.3.4");

  // IPv6 has no broadcast address.
  errno = 0;
  CHECK(addr_bcast(&a, &b) == -1);
  CHECK(errno == EINVAL);
}

void test_ip_checksum() {
  static const unsigned char expected[IP_HDR_LEN] = {
      0x45, 0x00, 0x00, 0x3c, 0x1c, 0x46, 0x40, 0x00, 0x40, 0x06,
      0xb1, 0xe6, 0xac, 0x10, 0x0a, 0x63, 0xac, 0x10, 0x0a, 0x0c};
  union {
    ip_hdr ip;
    unsigned char bytes[IP_HDR_LEN];
  } hdr;

  std::memset(&hdr, 0, sizeof hdr);
  ip_pack_hdr(&hdr.ip, 0, 0x3c, 0x1c46, IP_DF, 64, IP_PROTO_TCP,
              htonl(0xac100a63), htonl(0xac100a0c));
  ip_checksum(&hdr.ip, IP_HDR_LEN);
  CHECK(hdr.ip.ip_sum == htons(0xb1e6));
  CHECK(std::memcmp(hdr.bytes, expected, IP_HDR_LEN) == 0);
}

void test_rand() {
  unsigned char buf[16], other[16];
  rand_t *r = rand_open();

  CHECK(r != NULL);
  if (r == NULL)
    return;
  CHECK(rand_get(r, buf, sizeof buf) == 0);
  CHECK(rand_get(r, other, sizeof other) == 0);
  CHECK(std::memcmp(buf, other, sizeof buf) != 0);

  CHECK(rand_set(r, "cabin", 5) == 0);
  CHECK(rand_uint16(r) == 0x2d78);
  CHECK(rand_uint8(r) == 0xe2);
  CHECK(rand_close(r) == NULL);
}

struct IntfCount {
  int all;
  int loopback;
};

int count_intf(const intf_entry *entry, void *arg) {
  IntfCount *count = static_cast<IntfCount *>(arg);

  ++count->all;
  if ((entry->intf_flags & INTF_FLAG_LOOPBACK) != 0 &&
      entry->intf_addr.addr_type == ADDR_TYPE_IP &&
      entry->intf_addr.addr_ip == htonl(0x7f000001))
    ++count->loopback;
  return 0;
}

void test_intf() {
  IntfCount count = {0, 0};
  intf_t *intf = intf_open();

  CHECK(intf != NULL);
  if (intf == NULL)
    return;
  CHECK(intf_loop(intf, count_intf, &count) == 0);
  CHECK(count.all > 0);
  CHECK(count.loopback == 1);
  CHECK(intf_close(intf) == NULL);
}

} // namespace

int main() {
  test_ipv4();
  test_eth();
  test_ipv6();
  test_ip_checksum();
  test_rand();
  test_intf();
  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("dnet C++ consumer: ok");
  return 0;
}
