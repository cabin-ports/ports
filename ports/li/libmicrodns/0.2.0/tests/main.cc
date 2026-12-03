// Parses a PTR answer with a compressed name, builds an A answer and parses it
// back, and checks mdns_strerror.  include/mdns.h has no extern "C", so the
// include wraps it in one.  No sockets: the CI sandboxes may forbid them.
#include <microdns/microdns.h>
extern "C" {
#include <mdns.h>
}

#include <cerrno>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

#define CHECK(expr)                                                        \
  do {                                                                     \
    if (!(expr)) {                                                         \
      std::fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__, #expr); \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

// "_ipp._tcp.local" PTR "printer" plus a pointer to the owner name.
const uint8_t ptr_answer[] = {
    0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x04, 0x5f, 0x69, 0x70, 0x70, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05, 0x6c,
    0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01, 0x00, 0x00, 0x11,
    0x94, 0x00, 0x0a, 0x07, 0x70, 0x72, 0x69, 0x6e, 0x74, 0x65, 0x72, 0xc0,
    0x0c,
};

// "router.local" A 10.0.0.1, TTL 120, with the cache-flush bit.
const uint8_t a_answer[] = {
    0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x06, 0x72, 0x6f, 0x75, 0x74, 0x65, 0x72, 0x05, 0x6c, 0x6f, 0x63, 0x61,
    0x6c, 0x00, 0x00, 0x01, 0x80, 0x01, 0x00, 0x00, 0x00, 0x78, 0x00, 0x04,
    0x0a, 0x00, 0x00, 0x01,
};

void check_strerror() {
  char buf[256];
  // -1 and -4 are MDNS_STDERR and MDNS_ERROR (compat/compat.h:27, :30).
#ifndef _WIN32
  std::memset(buf, 0, sizeof buf);
  errno = ENOENT;
  CHECK(mdns_strerror(-1, buf, sizeof buf) == 0);
  CHECK(std::strcmp(buf, std::strerror(ENOENT)) == 0);
#endif
  std::strcpy(buf, "unchanged");
  CHECK(mdns_strerror(-4, buf, sizeof buf) == -1);
  CHECK(buf[0] == '\0');
  CHECK(mdns_strerror(-1, buf, 0) == -1);
}

void check_parse() {
  mdns_hdr hdr;
  std::memset(&hdr, 0, sizeof hdr);
  rr_entry* entries = 0;
  CHECK(mdns_parse(&hdr, &entries, ptr_answer, sizeof ptr_answer) == 0);
  CHECK(hdr.flags == (FLAG_QR | FLAG_AA) && hdr.num_qn == 0 && hdr.num_ans_rr == 1);
  CHECK(entries != 0);
  if (entries == 0)
    return;
  CHECK(entries->next == 0 && entries->type == RR_PTR && entries->ttl == 4500);
  CHECK(std::strcmp(entries->name, "_ipp._tcp.local") == 0);
  CHECK(std::strcmp(entries->data.PTR.domain, "printer._ipp._tcp.local") == 0);
  mdns_free(entries);
  CHECK(mdns_parse(&hdr, &entries, ptr_answer, sizeof ptr_answer - 1) == -4);
  CHECK(entries == 0);
}

void check_write() {
  static const uint8_t address[4] = {10, 0, 0, 1};
  char name[] = "router.local";
  rr_entry record;
  std::memset(&record, 0, sizeof record);
  record.name = name;
  record.type = RR_A;
  record.rr_class = RR_IN;
  record.msbit = 1;
  record.ttl = 120;
  std::memcpy(&record.data.A.addr, address, sizeof address);
  mdns_hdr hdr;
  std::memset(&hdr, 0, sizeof hdr);
  hdr.flags = FLAG_QR | FLAG_AA;
  hdr.num_ans_rr = 1;
  uint8_t buf[128];
  size_t length = 0;
  CHECK(mdns_write(&hdr, &record, buf, sizeof buf, &length) == 0);
  CHECK(length == sizeof a_answer && std::memcmp(buf, a_answer, length) == 0);

  rr_entry* parsed = 0;
  CHECK(mdns_parse(&hdr, &parsed, buf, length) == 0);
  CHECK(parsed != 0);
  if (parsed == 0)
    return;
  CHECK(parsed->type == RR_A && parsed->msbit == 1 && parsed->data_len == 4);
  CHECK(std::strcmp(parsed->name, "router.local") == 0);
  CHECK(std::strcmp(parsed->data.A.addr_str, "10.0.0.1") == 0);
  mdns_free(parsed);
}

}  // namespace

int main() {
  check_strerror();
  check_parse();
  check_write();
  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::fputs("libmicrodns C++ consumer: ok\n", stderr);
  return 0;
}
