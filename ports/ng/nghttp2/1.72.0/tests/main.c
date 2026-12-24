#ifdef _MSC_VER
#define ssize_t intptr_t
#endif
#include <nghttp2/nghttp2.h>

#include <stdio.h>
#include <string.h>

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      fprintf(stderr, "line %d: %s\n", __LINE__, #condition);                  \
      return 1;                                                                \
    }                                                                          \
  } while (0)

#define NV(name, value)                                                        \
  {(uint8_t *)(name), (uint8_t *)(value), sizeof(name) - 1, sizeof(value) - 1, \
   NGHTTP2_NV_FLAG_NONE}

static const char body[] = "hello over HTTP/2";

struct peer {
  char path[32];
  char status[8];
  char received[64];
  size_t received_length;
  uint32_t closed_with;
  int closed;
};

static void copy(char *to, size_t size, const uint8_t *from, size_t length) {
  if (length < size) {
    memcpy(to, from, length);
    to[length] = '\0';
  }
}

static int on_header(nghttp2_session *session, const nghttp2_frame *frame,
                     const uint8_t *name, size_t name_length,
                     const uint8_t *value, size_t value_length, uint8_t flags,
                     void *user_data) {
  struct peer *peer = user_data;
  (void)session;
  (void)frame;
  (void)flags;
  if (name_length == 5 && memcmp(name, ":path", 5) == 0)
    copy(peer->path, sizeof(peer->path), value, value_length);
  if (name_length == 7 && memcmp(name, ":status", 7) == 0)
    copy(peer->status, sizeof(peer->status), value, value_length);
  return 0;
}

static int on_data(nghttp2_session *session, uint8_t flags, int32_t stream_id,
                   const uint8_t *data, size_t length, void *user_data) {
  struct peer *peer = user_data;
  (void)session;
  (void)flags;
  (void)stream_id;
  if (length > sizeof(peer->received) - peer->received_length)
    return NGHTTP2_ERR_CALLBACK_FAILURE;
  memcpy(peer->received + peer->received_length, data, length);
  peer->received_length += length;
  return 0;
}

static int on_close(nghttp2_session *session, int32_t stream_id,
                    uint32_t error_code, void *user_data) {
  struct peer *peer = user_data;
  (void)session;
  (void)stream_id;
  peer->closed = 1;
  peer->closed_with = error_code;
  return 0;
}

static nghttp2_ssize read_body(nghttp2_session *session, int32_t stream_id,
                               uint8_t *buffer, size_t length,
                               uint32_t *data_flags,
                               nghttp2_data_source *source, void *user_data) {
  (void)session;
  (void)stream_id;
  (void)source;
  (void)user_data;
  if (length < sizeof(body) - 1)
    return NGHTTP2_ERR_CALLBACK_FAILURE;
  memcpy(buffer, body, sizeof(body) - 1);
  *data_flags |= NGHTTP2_DATA_FLAG_EOF;
  return (nghttp2_ssize)(sizeof(body) - 1);
}

/* The server answers a request once it has arrived completely. */
static int on_request(nghttp2_session *session, const nghttp2_frame *frame,
                      void *user_data) {
  const nghttp2_nv headers[] = {NV(":status", "200")};
  nghttp2_data_provider2 provider;
  (void)user_data;
  if (frame->hd.type != NGHTTP2_HEADERS ||
      !(frame->hd.flags & NGHTTP2_FLAG_END_STREAM))
    return 0;
  memset(&provider, 0, sizeof(provider));
  provider.read_callback = read_body;
  return nghttp2_submit_response2(session, frame->hd.stream_id, headers, 1,
                                  &provider);
}

/* Hands everything FROM has to send to TO; returns the bytes, or -1. */
static long transfer(nghttp2_session *from, nghttp2_session *to) {
  long total = 0;
  for (;;) {
    const uint8_t *data;
    nghttp2_ssize length = nghttp2_session_mem_send2(from, &data);
    if (length < 0)
      return -1;
    if (length == 0)
      return total;
    if (nghttp2_session_mem_recv2(to, data, (size_t)length) != length)
      return -1;
    total += (long)length;
  }
}

int main(void) {
  const nghttp2_nv request[] = {NV(":method", "GET"), NV(":scheme", "https"),
                                NV(":authority", "example.com"),
                                NV(":path", "/greeting")};
  static const char http1[] = "GET / HTTP/1.1\r\nHost: example.com\r\n\r\n";
  struct peer client_state, server_state;
  nghttp2_session_callbacks *callbacks;
  nghttp2_session *client, *server, *other;
  long moved;

  CHECK(strcmp(nghttp2_version(0)->version_str, NGHTTP2_VERSION) == 0);
  memset(&client_state, 0, sizeof(client_state));
  memset(&server_state, 0, sizeof(server_state));

  CHECK(nghttp2_session_callbacks_new(&callbacks) == 0);
  nghttp2_session_callbacks_set_on_header_callback(callbacks, on_header);
  nghttp2_session_callbacks_set_on_data_chunk_recv_callback(callbacks, on_data);
  nghttp2_session_callbacks_set_on_stream_close_callback(callbacks, on_close);
  CHECK(nghttp2_session_client_new(&client, callbacks, &client_state) == 0);
  nghttp2_session_callbacks_set_on_frame_recv_callback(callbacks, on_request);
  CHECK(nghttp2_session_server_new(&server, callbacks, &server_state) == 0);
  CHECK(nghttp2_session_server_new(&other, callbacks, &server_state) == 0);
  nghttp2_session_callbacks_del(callbacks);

  CHECK(nghttp2_submit_settings(client, NGHTTP2_FLAG_NONE, NULL, 0) == 0);
  CHECK(nghttp2_submit_settings(server, NGHTTP2_FLAG_NONE, NULL, 0) == 0);
  CHECK(nghttp2_submit_request2(client, NULL, request, 4, NULL, NULL) == 1);
  do {
    const long sent = transfer(client, server);
    const long answered = transfer(server, client);
    CHECK(sent >= 0 && answered >= 0);
    moved = sent + answered;
  } while (moved > 0);

  CHECK(strcmp(server_state.path, "/greeting") == 0);
  CHECK(strcmp(client_state.status, "200") == 0);
  CHECK(client_state.received_length == sizeof(body) - 1);
  CHECK(memcmp(client_state.received, body, sizeof(body) - 1) == 0);
  CHECK(client_state.closed && client_state.closed_with == NGHTTP2_NO_ERROR);

  nghttp2_session_del(client);
  nghttp2_session_del(server);

  /* A server refuses a client that does not speak HTTP/2.  This function
     returns ssize_t. */
  CHECK(nghttp2_session_mem_recv(other, (const uint8_t *)http1,
                                 sizeof(http1) - 1) ==
        NGHTTP2_ERR_BAD_CLIENT_MAGIC);
  nghttp2_session_del(other);
  return 0;
}
