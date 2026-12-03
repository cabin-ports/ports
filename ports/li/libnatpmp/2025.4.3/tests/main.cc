// The C++ view of the API that needs no socket and no routing table: natpmp.h
// links as C from C++, strnatpmperr names each error, and the request
// builders fill the wire bytes of a zeroed natpmp_t whose s is -1, so their
// send fails deterministically without opening a socket.
#define ENABLE_STRNATPMPERR
#include <natpmp.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

}  // namespace

int main() {
  CHECK(std::string(strnatpmperr(NATPMP_ERR_INVALIDARGS)) == "invalid arguments");
  CHECK(std::string(strnatpmperr(NATPMP_ERR_NOPENDINGREQ)) == "no pending request");
  CHECK(std::string(strnatpmperr(NATPMP_ERR_NOGATEWAYSUPPORT)) ==
        "the gateway does not support nat-pmp");
  CHECK(std::string(strnatpmperr(NATPMP_ERR_OUTOFRESOURCES)) ==
        "nat-pmp server out of resources");
  CHECK(std::string(strnatpmperr(-1000)) == "Unknown libnatpmp error");

  natpmp_t p;
  std::memset(&p, 0, sizeof p);
  p.s = -1;
  natpmpresp_t resp;
  timeval tv;
  CHECK(initnatpmp(0, 1, 0) == NATPMP_ERR_INVALIDARGS);
  CHECK(sendnewportmappingrequest(&p, 7, 1, 1, 1) == NATPMP_ERR_INVALIDARGS);
  CHECK(getnatpmprequesttimeout(&p, &tv) == NATPMP_ERR_NOPENDINGREQ);
  CHECK(readnatpmpresponseorretry(&p, &resp) == NATPMP_ERR_NOPENDINGREQ);

  // UDP mapping of private port 4500 to public port 4501 for 0x01020304 s.
  CHECK(sendnewportmappingrequest(&p, NATPMP_PROTOCOL_UDP, 4500, 4501,
                                  0x01020304) == NATPMP_ERR_SENDERR);
  const unsigned char want[12] = {0, 1, 0, 0, 0x11, 0x94,
                                  0x11, 0x95, 1, 2, 3, 4};
  CHECK(p.pending_request_len == 12);
  CHECK(std::memcmp(p.pending_request, want, 12) == 0);
  CHECK(getnatpmprequesttimeout(&p, &tv) == 0);

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("ok");
  return 0;
}
