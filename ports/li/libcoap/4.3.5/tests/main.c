/* libcoap without a network: the build's identity and feature set, URI
 * splitting into options, option and integer encoding, a request built and
 * one parsed from fixed bytes (printed alike by coap_show_pdu), and block-wise
 * arithmetic.  It opens no socket.  The same text builds as C++ (main.cc). */
#include <coap3/coap.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, int line, const char *what) {
  if (!ok) {
    fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr) != 0, __LINE__, #expr)

static char logged[512];

static void on_log(coap_log_t level, const char *message) {
  size_t used = strlen(logged);
  (void)level;
  if (used + strlen(message) < sizeof(logged))
    memcpy(logged + used, message, strlen(message) + 1);
}

static int same(const uint8_t *got, size_t len, const char *want) {
  return len == strlen(want) && memcmp(got, want, len) == 0;
}

static void identity(void) {
  CHECK(strcmp(coap_package_name(), "libcoap") == 0);
  CHECK(strcmp(coap_package_version(), "libcoap 4.3.5b") == 0);
  CHECK(strcmp(coap_package_build(), "4.3.5b") == 0);
  CHECK(LIBCOAP_VERSION == 4003005ULL);

  CHECK(coap_client_is_supported() == 1);
  CHECK(coap_server_is_supported() == 1);
  CHECK(coap_proxy_is_supported() == 1);
  CHECK(coap_async_is_supported() == 1);
  CHECK(coap_ipv4_is_supported() == 1);
  CHECK(coap_ipv6_is_supported() == 1);
  CHECK(coap_af_unix_is_supported() == 1);
  CHECK(coap_tcp_is_supported() == 1);
  CHECK(coap_ws_is_supported() == 1);
  CHECK(coap_q_block_is_supported() == 1);
  CHECK(coap_observe_persist_is_supported() == 1);
  /* No TLS library: no DTLS, TLS, secure WebSockets or OSCORE. */
  CHECK(coap_dtls_is_supported() == 0);
  CHECK(coap_tls_is_supported() == 0);
  CHECK(coap_wss_is_supported() == 0);
  CHECK(coap_oscore_is_supported() == 0);
  CHECK(coap_get_tls_library_version()->type == COAP_TLS_LIBRARY_NOTLS);
#if defined(__linux__)
  CHECK(coap_epoll_is_supported() == 1);
#else
  CHECK(coap_epoll_is_supported() == 0);
#endif
#if defined(_WIN32)
  CHECK(coap_threadsafe_is_supported() == 0);
#else
  CHECK(coap_threadsafe_is_supported() == 1);
#endif

  CHECK(strcmp(coap_response_phrase(COAP_RESPONSE_CODE(404)), "Not Found") == 0);
  CHECK(strcmp(coap_response_phrase(COAP_RESPONSE_CODE(205)), "Content") == 0);
  CHECK(coap_response_phrase(0x7f) == NULL);
}

/* Integers in the fewest bytes, and option headers with extended delta and
 * length fields (RFC 7252, section 3.1). */
static void encoding(void) {
  uint8_t buf[32];
  uint8_t value[16];
  coap_option_t option;
  static const uint8_t query[] = {0xd3, 0x02, 'x', '=', '1'};
  static const uint8_t long_header[] = {0xed, 0x00, 0x1f, 0x03};

  CHECK(coap_encode_var_safe(buf, 4, 0) == 0);
  CHECK(coap_encode_var_safe(buf, 4, 300) == 2);
  CHECK(buf[0] == 0x01 && buf[1] == 0x2c);
  CHECK(coap_decode_var_bytes(buf, 2) == 300);
  CHECK(coap_encode_var_safe(buf, 4, 0x01020304) == 4);
  CHECK(coap_encode_var_safe8(buf, 8, 0x0102030405ULL) == 5);
  CHECK(coap_decode_var_bytes8(buf, 5) == 0x0102030405ULL);

  CHECK(coap_opt_encode(buf, sizeof(buf), 15, (const uint8_t *)"x=1", 3) == 5);
  CHECK(memcmp(buf, query, sizeof(query)) == 0);

  memset(value, 'p', sizeof(value));
  CHECK(coap_opt_encode_size(300, sizeof(value)) == 20);
  CHECK(coap_opt_encode(buf, sizeof(buf), 300, value, sizeof(value)) == 20);
  CHECK(memcmp(buf, long_header, sizeof(long_header)) == 0);
  CHECK(coap_opt_parse(buf, 20, &option) == 20);
  CHECK(option.delta == 300);
  CHECK(option.length == 16);
  CHECK(option.value == buf + 4);
  CHECK(coap_opt_encode(buf, 10, 300, value, sizeof(value)) == 0);
}

/* A request for coap://example.com:5700/a/./b/../c%41?x=1&y=2 with token
 * ab cd and payload "hi", as these bytes put it on the wire. */
static const uint8_t wire[] = {
  0x42, 0x01, 0x12, 0x34, 0xab, 0xcd,
  0xb1, 'a', 0x02, 'c', 'A', 0x43, 'x', '=', '1', 0x03, 'y', '=', '2',
  0xff, 'h', 'i',
};
static const char shown[] =
  "v:1 t:CON c:GET i:1234 {abcd} [ Uri-Path:a, Uri-Path:cA, Uri-Query:x=1,"
  " Uri-Query:y=2 ] :: 'hi'\n";

static void requests(void) {
  const char *text = "coap://example.com:5700/a/./b/../c%41?x=1&y=2";
  static const uint8_t token[] = {0xab, 0xcd};
  coap_uri_t uri;
  coap_optlist_t *options = NULL;
  coap_pdu_t *built;
  coap_pdu_t *parsed;
  coap_opt_iterator_t it;
  coap_opt_t *opt;
  coap_bin_const_t got_token;
  size_t len;
  const uint8_t *data;

  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == 0);
  CHECK(uri.scheme == COAP_URI_SCHEME_COAP);
  CHECK(same(uri.host.s, uri.host.length, "example.com"));
  CHECK(uri.port == 5700);
  CHECK(same(uri.path.s, uri.path.length, "a/./b/../c%41"));
  CHECK(same(uri.query.s, uri.query.length, "x=1&y=2"));

  text = "coap+ws://[::1]/";
  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == 0);
  CHECK(uri.scheme == COAP_URI_SCHEME_COAP_WS);
  CHECK(same(uri.host.s, uri.host.length, "::1"));
  CHECK(uri.port == 80);
  CHECK(uri.path.length == 0);

  logged[0] = '\0';
  text = "foo://example.com";
  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == -1);
  CHECK(strcmp(logged, "foo URI scheme unknown\n") == 0);
  logged[0] = '\0';
  text = "coaps://example.com";
  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == -1);
  CHECK(strcmp(logged,
               "coaps URI scheme not supported in this version of libcoap\n") == 0);
  text = "coap://example.com:65536/";
  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == -4);

  text = "coap://example.com:5700/a/./b/../c%41?x=1&y=2";
  CHECK(coap_split_uri((const uint8_t *)text, strlen(text), &uri) == 0);
  CHECK(coap_uri_into_optlist(&uri, NULL, &options, 0) == 1);
  built = coap_pdu_init(COAP_MESSAGE_CON, COAP_REQUEST_CODE_GET, 0x1234, 256);
  CHECK(built != NULL);
  CHECK(coap_add_token(built, sizeof(token), token) == 1);
  CHECK(coap_add_optlist_pdu(built, &options) == 1);
  CHECK(coap_add_data(built, 2, (const uint8_t *)"hi") == 1);
  coap_delete_optlist(options);

  parsed = coap_pdu_init(COAP_MESSAGE_CON, COAP_EMPTY_CODE, 0, 256);
  CHECK(parsed != NULL);
  CHECK(coap_pdu_parse(COAP_PROTO_UDP, wire, sizeof(wire), parsed) == 1);
  CHECK(coap_pdu_get_type(parsed) == COAP_MESSAGE_CON);
  CHECK(coap_pdu_get_code(parsed) == COAP_REQUEST_CODE_GET);
  CHECK(coap_pdu_get_mid(parsed) == 0x1234);
  got_token = coap_pdu_get_token(parsed);
  CHECK(got_token.length == 2 && memcmp(got_token.s, token, 2) == 0);
  CHECK(coap_get_data(parsed, &len, &data) == 1);
  CHECK(same(data, len, "hi"));
  CHECK(coap_option_iterator_init(parsed, &it, COAP_OPT_ALL) != NULL);
  opt = coap_option_next(&it);
  CHECK(opt != NULL && it.number == COAP_OPTION_URI_PATH);
  CHECK(opt != NULL && same(coap_opt_value(opt), coap_opt_length(opt), "a"));
  opt = coap_option_next(&it);
  CHECK(opt != NULL && same(coap_opt_value(opt), coap_opt_length(opt), "cA"));
  opt = coap_option_next(&it);
  CHECK(opt != NULL && it.number == COAP_OPTION_URI_QUERY);
  opt = coap_check_option(parsed, COAP_OPTION_URI_QUERY, &it);
  CHECK(opt != NULL && same(coap_opt_value(opt), coap_opt_length(opt), "x=1"));

  coap_set_show_pdu_output(0);
  logged[0] = '\0';
  coap_show_pdu(COAP_LOG_WARN, built);
  CHECK(strcmp(logged, shown) == 0);
  logged[0] = '\0';
  coap_show_pdu(COAP_LOG_WARN, parsed);
  CHECK(strcmp(logged, shown) == 0);

  /* A token that runs past the end of the message. */
  CHECK(coap_pdu_parse(COAP_PROTO_UDP, wire, 5, parsed) == 0);

  coap_delete_pdu(built);
  coap_delete_pdu(parsed);
}

/* Block2 (RFC 7959): block 1 of 1024 bytes does not fit a 256-byte response,
 * so it becomes block 8 of 128 bytes, the same offset 1024. */
static void blocks(void) {
  static const uint8_t token[] = {0x01, 0x02};
  uint8_t body[3000];
  coap_block_t block;
  coap_block_t got;
  coap_pdu_t *response;
  coap_opt_iterator_t it;
  coap_opt_t *opt;
  size_t len;
  const uint8_t *data;
  size_t i;

  for (i = 0; i < sizeof(body); ++i)
    body[i] = (uint8_t)('a' + i % 26);

  CHECK(coap_more_blocks(3000, 8, 3) == 1);
  CHECK(coap_more_blocks(1152, 8, 3) == 0);

  response = coap_pdu_init(COAP_MESSAGE_ACK, COAP_RESPONSE_CODE_CONTENT,
                           0x0101, 256);
  CHECK(response != NULL);
  CHECK(coap_add_token(response, sizeof(token), token) == 1);
  block.num = 1;
  block.m = 0;
  block.szx = 6;
  CHECK(coap_write_block_opt(&block, COAP_OPTION_BLOCK2, response, sizeof(body)) == 1);
  CHECK(coap_get_block(response, COAP_OPTION_BLOCK2, &got) == 1);
  CHECK(got.num == 8);
  CHECK(got.m == 1);
  CHECK(got.szx == 3);
  opt = coap_check_option(response, COAP_OPTION_BLOCK2, &it);
  CHECK(opt != NULL && coap_opt_length(opt) == 1 && coap_opt_value(opt)[0] == 0x8b);
  CHECK(opt != NULL && coap_opt_block_num(opt) == 8);
  CHECK(opt != NULL && COAP_OPT_BLOCK_SZX(opt) == 3);
  CHECK(opt != NULL && COAP_OPT_BLOCK_MORE(opt) != 0);

  CHECK(coap_add_block(response, sizeof(body), body, 8, 3) == 1);
  CHECK(coap_get_data(response, &len, &data) == 1);
  CHECK(len == 128);
  CHECK(data[0] == 'k' && memcmp(data, body + 1024, 128) == 0);
  CHECK(coap_get_block(response, COAP_OPTION_BLOCK1, &got) == 0);
  coap_delete_pdu(response);
}

int main(void) {
  coap_startup();
  coap_set_log_handler(on_log);
  identity();
  encoding();
  requests();
  blocks();
  coap_cleanup();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  return 0;
}
