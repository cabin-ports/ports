#include <stdio.h>
#include <string.h>

#include <ikcp.h>

#define CHECK(c)                                                          \
  do {                                                                    \
    if (!(c)) {                                                           \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      return 1;                                                           \
    }                                                                     \
  } while (0)

#define MAX_PKTS 8

struct capture {
  char pkt[MAX_PKTS][2048];
  int len[MAX_PKTS];
  int n;
};

static int capture_output(const char *buf, int len, ikcpcb *kcp, void *user) {
  capture *c = static_cast<capture *>(user);
  static_cast<void>(kcp);
  if (c->n >= MAX_PKTS || len > (int)sizeof c->pkt[0]) return -1;
  memcpy(c->pkt[c->n], buf, (size_t)len);
  c->len[c->n++] = len;
  return 0;
}

static int deliver(ikcpcb *dst, const struct capture *c) {
  int i;
  for (i = 0; i < c->n; i++)
    if (ikcp_input(dst, c->pkt[i], c->len[i]) != 0) return 0;
  return 1;
}

int main(void) {
  struct capture ca, cb;
  char buf[4096], msg[3000];
  ikcpcb *a, *b;
  int i;

  memset(&ca, 0, sizeof ca);
  memset(&cb, 0, sizeof cb);
  a = ikcp_create(0x11223344, &ca);
  b = ikcp_create(0x11223344, &cb);
  CHECK(a && b);
  ikcp_setoutput(a, capture_output);
  ikcp_setoutput(b, capture_output);
  /* nc = 1: no congestion window, so the first flush is not held back. */
  CHECK(ikcp_nodelay(a, 1, 10, 2, 1) == 0);
  CHECK(ikcp_nodelay(b, 1, 10, 2, 1) == 0);

  /* Empty receive queue. */
  CHECK(ikcp_peeksize(b) == -1);
  CHECK(ikcp_recv(b, buf, sizeof buf) == -1);

  /* One small message: a 24-byte header plus 5 bytes of payload. */
  CHECK(ikcp_send(a, "hello", 5) == 5);
  CHECK(ikcp_waitsnd(a) == 1);
  ikcp_update(a, 0);
  CHECK(ca.n == 1 && ca.len[0] == 29);
  CHECK(ikcp_getconv(ca.pkt[0]) == 0x11223344);
  CHECK((unsigned char)ca.pkt[0][4] == 81); /* IKCP_CMD_PUSH */
  CHECK(memcmp(ca.pkt[0] + 24, "hello", 5) == 0);

  CHECK(deliver(b, &ca));
  CHECK(ikcp_peeksize(b) == 5);
  CHECK(ikcp_recv(b, buf, sizeof buf) == 5);
  CHECK(memcmp(buf, "hello", 5) == 0);
  CHECK(ikcp_recv(b, buf, sizeof buf) == -1);

  /* The receiver acknowledges; the sender's queue drains. */
  ikcp_update(b, 0);
  CHECK(cb.n == 1 && cb.len[0] == 24);
  CHECK(ikcp_getconv(cb.pkt[0]) == 0x11223344);
  CHECK((unsigned char)cb.pkt[0][4] == 82); /* IKCP_CMD_ACK */
  CHECK(deliver(a, &cb));
  CHECK(ikcp_waitsnd(a) == 0);

  /* A message larger than the 1376-byte MSS is fragmented and reassembled. */
  for (i = 0; i < (int)sizeof msg; i++) msg[i] = (char)(i * 7 + 3);
  ca.n = cb.n = 0;
  CHECK(ikcp_send(a, msg, sizeof msg) == 3000);
  CHECK(ikcp_waitsnd(a) == 3);
  ikcp_update(a, 10);
  CHECK(ca.n == 3);
  CHECK(ca.len[0] == 1400 && ca.len[1] == 1400 && ca.len[2] == 24 + 248);
  CHECK(ca.pkt[0][5] == 2 && ca.pkt[1][5] == 1 && ca.pkt[2][5] == 0);

  /* A partial message is not readable yet. */
  CHECK(ikcp_input(b, ca.pkt[0], ca.len[0]) == 0);
  CHECK(ikcp_input(b, ca.pkt[1], ca.len[1]) == 0);
  CHECK(ikcp_peeksize(b) == -1);
  CHECK(ikcp_recv(b, buf, sizeof buf) == -2);
  CHECK(ikcp_input(b, ca.pkt[2], ca.len[2]) == 0);
  CHECK(ikcp_peeksize(b) == 3000);
  CHECK(ikcp_recv(b, buf, 100) == -3); /* buffer too small */
  CHECK(ikcp_recv(b, buf, sizeof buf) == 3000);
  CHECK(memcmp(buf, msg, sizeof msg) == 0);

  ikcp_update(b, 10);
  CHECK(cb.n == 1 && cb.len[0] == 3 * 24);
  CHECK(deliver(a, &cb));
  CHECK(ikcp_waitsnd(a) == 0);

  /* A packet for another conversation is rejected. */
  CHECK(ikcp_input(b, "\x01\x02\x03\x04" "\x51" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 24) < 0);

  ikcp_release(a);
  ikcp_release(b);
  puts("kcp ok");
  return 0;
}
