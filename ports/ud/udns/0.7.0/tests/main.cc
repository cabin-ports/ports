#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include <udns.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

int main(void) {
  dnsc_t dn[DNS_MAXDN], dn2[DNS_MAXDN];
  char name[DNS_MAXNAME];
  int isabs = -1;

  check(strcmp(dns_version(), "0.7") == 0, "dns_version");

  check(dns_ptodn("www.example.com", 0, dn, sizeof dn, &isabs) == 17 &&
            isabs == 0,
        "dns_ptodn relative");
  check(dns_dnlabels(dn) == 3 && dns_dnlen(dn) == 17, "dns_dnlabels/dnlen");
  check(dns_dntop(dn, name, sizeof name) == 16 &&
            strcmp(name, "www.example.com") == 0,
        "dns_dntop");
  check(dns_ptodn("WWW.Example.COM.", 0, dn2, sizeof dn2, &isabs) == 17 &&
            isabs == 1 && dns_dnequal(dn, dn2) == 17,
        "dns_ptodn absolute, case-insensitive dns_dnequal");
  check(dns_ptodn("a.b", 0, dn2, 3, NULL) == 0, "dns_ptodn too small");

  {
    struct in_addr in;
    struct in6_addr in6;
    char text[64];

    check(dns_pton(AF_INET, "192.0.2.1", &in) == 1 &&
              dns_a4ptodn(&in, "in-addr.arpa", dn, sizeof dn) > 0 &&
              dns_dntop(dn, name, sizeof name) > 0 &&
              strcmp(name, "1.2.0.192.in-addr.arpa") == 0,
          "dns_a4ptodn");
    check(dns_ntop(AF_INET, &in, text, sizeof text) != NULL &&
              strcmp(text, "192.0.2.1") == 0,
          "dns_ntop v4");

    check(dns_pton(AF_INET6, "2001:db8::1", &in6) == 1 &&
              dns_a6ptodn(&in6, "ip6.arpa", dn, sizeof dn) > 0 &&
              dns_dnlen(dn) == 74 &&
              dns_dntop(dn, name, sizeof name) > 0 &&
              strcmp(name,
                     "1.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.0.8.b.d."
                     "0.1.0.0.2.ip6.arpa") == 0,
          "dns_a6ptodn");
    check(dns_ntop(AF_INET6, &in6, text, sizeof text) != NULL &&
              strcmp(text, "2001:db8::1") == 0,
          "dns_ntop v6");
    check(dns_pton(AF_INET, "192.0.2.256", &in) <= 0, "dns_pton rejects");
  }

  check(strcmp(dns_typename(DNS_T_MX), "MX") == 0, "dns_typename");
  check(dns_findtypename("aaaa") == DNS_T_AAAA, "dns_findtypename");
  check(strcmp(dns_classname(DNS_C_IN), "IN") == 0, "dns_classname");
  check(strcmp(dns_rcodename(DNS_R_NXDOMAIN), "NXDOMAIN") == 0,
        "dns_rcodename");

  {
    /* A reply for www.example.com A IN: two answers, owner names compressed. */
    static const dnsc_t pkt[] = {
        0x12, 0x34, 0x81, 0x80, 0, 1, 0, 2, 0, 0, 0, 0,
        3,    'w',  'w',  'w',  7, 'e', 'x', 'a', 'm', 'p', 'l', 'e',
        3,    'c',  'o',  'm',  0, 0, 1, 0, 1,
        0xc0, 12,   0, 1, 0, 1, 0, 0, 1, 0x2c, 0, 4, 192, 0, 2, 1,
        0xc0, 12,   0, 1, 0, 1, 0, 0, 0, 60,   0, 4, 192, 0, 2, 2};
    struct dns_rr_a4 *a4 = NULL;

    check(dns_ptodn("www.example.com", 0, dn, sizeof dn, NULL) == 17,
          "dns_ptodn for parse");
    check(dns_parse_a4(dn, pkt, pkt + 12 + 17, pkt + sizeof pkt,
                       reinterpret_cast<void **>(&a4)) == 0 &&
              a4 != NULL && a4->dnsa4_nrr == 2 && a4->dnsa4_ttl == 60 &&
              strcmp(a4->dnsa4_qname, "www.example.com") == 0 &&
              memcmp(&a4->dnsa4_addr[0], "\xc0\x00\x02\x01", 4) == 0 &&
              memcmp(&a4->dnsa4_addr[1], "\xc0\x00\x02\x02", 4) == 0,
          "dns_parse_a4");
    free(a4);
  }

  return failures ? 1 : 0;
}
