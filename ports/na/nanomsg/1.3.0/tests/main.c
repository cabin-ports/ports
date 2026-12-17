#include <nanomsg/nn.h>
#include <nanomsg/inproc.h>
#include <nanomsg/ipc.h>
#include <nanomsg/unix.h>
#include <nanomsg/winpipe.h>
#include <nanomsg/tcp.h>
#include <nanomsg/ws.h>
#include <nanomsg/pair.h>
#include <nanomsg/pubsub.h>
#include <nanomsg/reqrep.h>
#include <nanomsg/pipeline.h>
#include <nanomsg/survey.h>
#include <nanomsg/bus.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                \
    }                                                            \
  } while (0)

static int transport_id(const char *name) {
  struct nn_symbol_properties symbol;
  const int size = sizeof symbol;
  int i;
  for (i = 0; nn_symbol_info(i, &symbol, size) == size; ++i) {
    if (symbol.ns == NN_NS_TRANSPORT && strcmp(symbol.name, name) == 0) {
      return symbol.value;
    }
  }
  return 0; /* Transport IDs are negative. */
}

static int open_socket(int protocol) {
  int s = nn_socket(AF_SP, protocol);
  int timeout = 5000;
  CHECK(s >= 0);
  CHECK(nn_setsockopt(s, NN_SOL_SOCKET, NN_RCVTIMEO, &timeout, sizeof timeout) == 0);
  CHECK(nn_setsockopt(s, NN_SOL_SOCKET, NN_SNDTIMEO, &timeout, sizeof timeout) == 0);
  return s;
}

static void check_recv(int s, const char *expected) {
  char buf[64];
  int n = nn_recv(s, buf, sizeof buf, 0);
  size_t len = strlen(expected);
  CHECK(n >= 0 && (size_t)n == len && len <= sizeof buf &&
        memcmp(buf, expected, len) == 0);
}

int main(void) {
  int ipc = transport_id("NN_IPC");
  int unix_id = transport_id("NN_UNIX");
  int winpipe = transport_id("NN_WINPIPE");
  CHECK(ipc == NN_IPC);
  CHECK(unix_id == NN_UNIX);
#ifdef _WIN32
  CHECK(winpipe == NN_WINPIPE);
  CHECK(ipc == winpipe);
#else
  CHECK(winpipe == 0);
  CHECK(ipc == unix_id);
#endif

  /* PAIR over inproc, both directions; the reply is received zero-copy. */
  {
    int a = open_socket(NN_PAIR);
    int b = open_socket(NN_PAIR);
    void *msg = NULL;
    int n;
    CHECK(nn_bind(a, "inproc://cabin-pair") >= 0);
    CHECK(nn_connect(b, "inproc://cabin-pair") >= 0);
    CHECK(nn_send(b, "hello", 5, 0) == 5);
    check_recv(a, "hello");
    CHECK(nn_send(a, "world!", 6, 0) == 6);
    n = nn_recv(b, &msg, NN_MSG, 0);
    CHECK(n == 6 && msg != NULL && memcmp(msg, "world!", 6) == 0);
    if (msg != NULL) {
      CHECK(nn_freemsg(msg) == 0);
    }
    CHECK(nn_close(b) == 0);
    CHECK(nn_close(a) == 0);
  }

  /* REQ/REP: the state machine rejects out-of-order calls with EFSM. */
  {
    int rep = open_socket(NN_REP);
    int req = open_socket(NN_REQ);
    char buf[8];
    CHECK(nn_bind(rep, "inproc://cabin-reqrep") >= 0);
    CHECK(nn_connect(req, "inproc://cabin-reqrep") >= 0);
    CHECK(nn_send(rep, "early", 5, 0) == -1 && nn_errno() == EFSM);
    CHECK(nn_recv(req, buf, sizeof buf, 0) == -1 && nn_errno() == EFSM);
    CHECK(nn_send(req, "ping", 4, 0) == 4);
    check_recv(rep, "ping");
    CHECK(nn_send(rep, "pong", 4, 0) == 4);
    check_recv(req, "pong");
    CHECK(nn_close(req) == 0);
    CHECK(nn_close(rep) == 0);
  }

  /* Errors: an unknown protocol, a malformed address, and the library's
     own error strings. */
  {
    int s;
    CHECK(nn_socket(AF_SP, 12345) == -1 && nn_errno() == EINVAL);
    s = open_socket(NN_PAIR);
    CHECK(nn_bind(s, "nosuch://x") == -1 && nn_errno() == EPROTONOSUPPORT);
    /* The sandbox forbids sockets, so skip live IPC, TCP and WebSocket
       endpoints. IPC rejects empty addresses before opening a socket or pipe. */
    CHECK(nn_bind(s, "ipc://") == -1 && nn_errno() == EINVAL);
    CHECK(nn_connect(s, "unix://") == -1 && nn_errno() == EINVAL);
    CHECK(nn_close(s) == 0);
    CHECK(strcmp(nn_strerror(ETERM), "Nanomsg library was terminated") == 0);
    CHECK(strcmp(nn_strerror(EFSM), "Operation cannot be performed in this state") == 0);
  }

  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("nanomsg: all checks passed");
  return 0;
}
