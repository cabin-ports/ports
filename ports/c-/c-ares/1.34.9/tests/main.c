#include <ares.h>

#include <stdio.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "failed: %s\n", what);
    ++failures;
  }
}

/* c-ares calls the functions below in place of the system's sockets.  They
   play a DNS server that knows one address. */
struct server {
  struct sockaddr_storage address;
  ares_socklen_t address_length;
  unsigned char *answer;
  size_t length;
};

/* What a lookup ends with. */
struct outcome {
  int status;
  char address[46];
};

static ares_socket_t open_socket(int domain, int type, int protocol,
                                 void *data) {
  (void)domain, (void)type, (void)protocol, (void)data;
  return 1;
}

static int close_socket(ares_socket_t socket, void *data) {
  (void)socket, (void)data;
  return 0;
}

static int set_option(ares_socket_t socket, ares_socket_opt_t option,
                      const void *value, ares_socklen_t size, void *data) {
  (void)socket, (void)option, (void)value, (void)size, (void)data;
  return 0;
}

static int connect_socket(ares_socket_t socket, const struct sockaddr *address,
                          ares_socklen_t length, unsigned int flags,
                          void *data) {
  struct server *server = data;
  (void)socket, (void)flags;
  memcpy(&server->address, address, length);
  server->address_length = length;
  return 0;
}

static ares_ssize_t send_packet(ares_socket_t socket, const void *packet,
                                size_t length, int flags,
                                const struct sockaddr *to,
                                ares_socklen_t to_length, void *data) {
  struct server *server = data;
  ares_dns_record_t *query = NULL;
  ares_dns_record_t *answer = NULL;
  ares_dns_rr_t *record = NULL;
  ares_dns_rec_type_t type;
  ares_dns_class_t class;
  const char *name;
  struct in_addr address;
  (void)socket, (void)flags, (void)to, (void)to_length;

  check(ares_dns_parse(packet, length, 0, &query) == ARES_SUCCESS &&
            ares_dns_record_query_get(query, 0, &name, &type, &class) ==
                ARES_SUCCESS &&
            strcmp(name, "www.example.test") == 0 && type == ARES_REC_TYPE_A &&
            class == ARES_CLASS_IN,
        "the question");
  if (query == NULL)
    return -1;
  ares_inet_pton(AF_INET, "192.0.2.7", &address);
  check(ares_dns_record_create(&answer, ares_dns_record_get_id(query),
                               ARES_FLAG_QR | ARES_FLAG_RD | ARES_FLAG_RA,
                               ARES_OPCODE_QUERY,
                               ARES_RCODE_NOERROR) == ARES_SUCCESS &&
            ares_dns_record_query_add(answer, name, type, class) ==
                ARES_SUCCESS &&
            ares_dns_record_rr_add(&record, answer, ARES_SECTION_ANSWER, name,
                                   type, class, 60) == ARES_SUCCESS &&
            ares_dns_rr_set_addr(record, ARES_RR_A_ADDR, &address) ==
                ARES_SUCCESS &&
            ares_dns_write(answer, &server->answer, &server->length) ==
                ARES_SUCCESS,
        "write the answer");
  ares_dns_record_destroy(answer);
  ares_dns_record_destroy(query);
  return (ares_ssize_t)length;
}

static ares_ssize_t receive_packet(ares_socket_t socket, void *buffer,
                                   size_t length, int flags,
                                   struct sockaddr *from,
                                   ares_socklen_t *from_length, void *data) {
  struct server *server = data;
  (void)socket, (void)flags;
  if (server->answer == NULL || server->length > length)
    return -1;
  memcpy(buffer, server->answer, server->length);
  memcpy(from, &server->address, server->address_length);
  *from_length = server->address_length;
  return (ares_ssize_t)server->length;
}

static void found(void *argument, int status, int timeouts,
                  struct ares_addrinfo *result) {
  struct outcome *outcome = argument;
  (void)timeouts;
  outcome->status = status;
  if (status != ARES_SUCCESS)
    return;
  ares_inet_ntop(AF_INET,
                 &((struct sockaddr_in *)result->nodes->ai_addr)->sin_addr,
                 outcome->address, sizeof(outcome->address));
  ares_freeaddrinfo(result);
}

int main(void) {
  struct ares_socket_functions_ex sockets = {0};
  struct ares_addrinfo_hints hints = {0};
  struct ares_options options = {0};
  struct server server = {0};
  ares_channel_t *channel = NULL;
  ares_fd_events_t readable = {1, ARES_FD_EVENT_READ};
  char lookups[] = "b";
  struct outcome outcome = {-1, ""};
  struct outcome local = {-1, ""};
  char *servers;
  int version;

  check(ares_library_init(ARES_LIB_INIT_ALL) == ARES_SUCCESS, "initialize");
  check(strcmp(ares_version(&version), ARES_VERSION_STR) == 0 &&
            version == ARES_VERSION,
        "version");
  check(ares_threadsafety() == ARES_TRUE, "threads");

  /* A name from the DNS alone, in the caller's own event loop. */
  sockets.version = 1;
  sockets.asocket = open_socket;
  sockets.aclose = close_socket;
  sockets.asetsockopt = set_option;
  sockets.aconnect = connect_socket;
  sockets.arecvfrom = receive_packet;
  sockets.asendto = send_packet;
  options.lookups = lookups;
  options.flags = ARES_FLAG_NOSEARCH;
  hints.ai_family = AF_INET;
  hints.ai_flags = ARES_AI_NOSORT;
  check(ares_init_options(&channel, &options,
                          ARES_OPT_LOOKUPS | ARES_OPT_FLAGS) == ARES_SUCCESS,
        "open a channel");
  check(ares_set_socket_functions_ex(channel, &sockets, &server) ==
                ARES_SUCCESS &&
            ares_set_servers_csv(channel, "192.0.2.53") == ARES_SUCCESS,
        "set the server");
  servers = ares_get_servers_csv(channel);
  check(servers != NULL && strstr(servers, "192.0.2.53") != NULL,
        "read the server back");
  ares_free_string(servers);
  ares_getaddrinfo(channel, "www.example.test", NULL, &hints, found, &outcome);
  check(ares_queue_active_queries(channel) == 1, "one query on its way");
  check(ares_process_fds(channel, &readable, 1, ARES_PROCESS_FLAG_NONE) ==
            ARES_SUCCESS,
        "process the answer");
  check(outcome.status == ARES_SUCCESS &&
            strcmp(outcome.address, "192.0.2.7") == 0,
        "the address answered");
  ares_destroy(channel);
  ares_free_string(server.answer);

  /* c-ares's own event thread starts and stops.  localhost needs no query. */
  channel = NULL;
  options.evsys = ARES_EVSYS_DEFAULT;
  check(ares_init_options(&channel, &options, ARES_OPT_EVENT_THREAD) ==
            ARES_SUCCESS,
        "open a channel with a thread");
  ares_getaddrinfo(channel, "localhost", NULL, &hints, found, &local);
  check(ares_queue_wait_empty(channel, 5000) == ARES_SUCCESS, "wait");
  check(local.status == ARES_SUCCESS && strcmp(local.address, "127.0.0.1") == 0,
        "localhost");
  ares_destroy(channel);

  ares_library_cleanup();
  return failures != 0;
}
