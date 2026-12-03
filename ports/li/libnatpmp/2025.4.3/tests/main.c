/* Checks the parts of the API that need no socket and no routing table:
 * strnatpmperr's strings, argument validation, and the request bytes that
 * sendpublicaddressrequest and sendnewportmappingrequest build.  The natpmp_t
 * is zeroed with s = -1, so the send fails deterministically without opening
 * a socket or touching the network. */
#define ENABLE_STRNATPMPERR
#include <natpmp.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(expr)                                                      \
  do {                                                                   \
    if (!(expr)) {                                                       \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #expr); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static void errors(void) {
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_INVALIDARGS), "invalid arguments") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_SOCKETERROR), "socket() failed") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_CANNOTGETGATEWAY),
               "cannot get default gateway ip address") == 0);
#ifdef _WIN32
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_CLOSEERR), "closesocket() failed") == 0);
#else
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_CLOSEERR), "close() failed") == 0);
#endif
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_RECVFROM), "recvfrom() failed") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_NOPENDINGREQ), "no pending request") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_NOGATEWAYSUPPORT),
               "the gateway does not support nat-pmp") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_CONNECTERR), "connect() failed") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_WRONGPACKETSOURCE),
               "packet not received from the default gateway") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_SENDERR), "send() failed") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_FCNTLERROR), "fcntl() failed") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_GETTIMEOFDAYERR),
               "gettimeofday() failed") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_UNSUPPORTEDVERSION),
               "unsupported nat-pmp version error from server") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_UNSUPPORTEDOPCODE),
               "unsupported nat-pmp opcode error from server") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_UNDEFINEDERROR),
               "undefined nat-pmp server error") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_NOTAUTHORIZED), "not authorized") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_NETWORKFAILURE), "network failure") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_ERR_OUTOFRESOURCES),
               "nat-pmp server out of resources") == 0);
  CHECK(strcmp(strnatpmperr(NATPMP_TRYAGAIN), "Unknown libnatpmp error") == 0);
  CHECK(strcmp(strnatpmperr(0), "Unknown libnatpmp error") == 0);
}

static void arguments(void) {
  natpmp_t p;
  natpmpresp_t resp;
  struct timeval tv;
  memset(&p, 0, sizeof p);
  p.s = -1;

  CHECK(NATPMP_PORT == 5351);
  CHECK(initnatpmp(NULL, 1, 0) == NATPMP_ERR_INVALIDARGS);
  CHECK(closenatpmp(NULL) == NATPMP_ERR_INVALIDARGS);
  CHECK(sendpublicaddressrequest(NULL) == NATPMP_ERR_INVALIDARGS);
  CHECK(sendnewportmappingrequest(NULL, NATPMP_PROTOCOL_TCP, 1, 1, 1) ==
        NATPMP_ERR_INVALIDARGS);
  CHECK(sendnewportmappingrequest(&p, 0, 1, 1, 1) == NATPMP_ERR_INVALIDARGS);
  CHECK(sendnewportmappingrequest(&p, 3, 1, 1, 1) == NATPMP_ERR_INVALIDARGS);
  CHECK(getnatpmprequesttimeout(NULL, &tv) == NATPMP_ERR_INVALIDARGS);
  CHECK(getnatpmprequesttimeout(&p, NULL) == NATPMP_ERR_INVALIDARGS);
  CHECK(readnatpmpresponseorretry(NULL, &resp) == NATPMP_ERR_INVALIDARGS);
  CHECK(readnatpmpresponseorretry(&p, NULL) == NATPMP_ERR_INVALIDARGS);

  /* Nothing is pending yet. */
  CHECK(getnatpmprequesttimeout(&p, &tv) == NATPMP_ERR_NOPENDINGREQ);
  CHECK(readnatpmpresponseorretry(&p, &resp) == NATPMP_ERR_NOPENDINGREQ);
}

static void requests(void) {
  natpmp_t p;
  struct timeval tv;
  static const unsigned char mapping[12] = {0, 2, 0, 0, 0x1f, 0x90,
                                            0xc3, 0x50, 0, 0, 0x0e, 0x10};

  memset(&p, 0, sizeof p);
  p.s = -1;
  CHECK(sendpublicaddressrequest(&p) == NATPMP_ERR_SENDERR);
  CHECK(p.has_pending_request == 1);
  CHECK(p.pending_request_len == 2);
  CHECK(p.pending_request[0] == 0 && p.pending_request[1] == 0);
  CHECK(p.try_number == 1);
  CHECK(getnatpmprequesttimeout(&p, &tv) == 0);
  CHECK(tv.tv_usec >= 0 && tv.tv_usec < 1000000);

  /* A TCP mapping of private port 8080 to public port 50000 for one hour,
   * big-endian after the version and opcode. */
  memset(&p, 0, sizeof p);
  p.s = -1;
  CHECK(sendnewportmappingrequest(&p, NATPMP_PROTOCOL_TCP, 8080, 50000, 3600) ==
        NATPMP_ERR_SENDERR);
  CHECK(p.pending_request_len == 12);
  CHECK(memcmp(p.pending_request, mapping, 12) == 0);

  memset(&p, 0, sizeof p);
  p.s = -1;
  CHECK(sendnewportmappingrequest(&p, NATPMP_PROTOCOL_UDP, 1, 0, 0) ==
        NATPMP_ERR_SENDERR);
  CHECK(p.pending_request[1] == NATPMP_PROTOCOL_UDP);
  CHECK(p.pending_request[5] == 1 && p.pending_request[7] == 0);

  /* With a request pending, reading from the invalid descriptor fails. */
  {
    natpmpresp_t resp;
    CHECK(readnatpmpresponseorretry(&p, &resp) == NATPMP_ERR_RECVFROM);
  }
}

int main(void) {
  errors();
  arguments();
  requests();
  if (failures) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("ok");
  return 0;
}
