/* Builds mDNS packets with mdns_write and parses them with mdns_parse (from
 * include/mdns.h, which the package puts on the include path), prints the
 * records with mdns_entries_print, and checks mdns_strerror against the
 * system's messages.  No sockets: the CI sandboxes may forbid them. */
#if defined(__linux__)
#define _POSIX_C_SOURCE 200112L /* gai_strerror in strict C */
#endif

#include <microdns/microdns.h>
#include <mdns.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <netdb.h>
#endif

static int failures = 0;

#define CHECK(expr)                                                      \
  do {                                                                   \
    if (!(expr)) {                                                       \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #expr); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

/* mdns_strerror's codes (compat/compat.h:26-31); no public header names
 * them. */
#define STDERR_CODE (-1)
#define NETERR_CODE (-2)
#define LKPERR_CODE (-3)
#define ERROR_CODE (-4)

/* A PTR answer whose data is "printer" and a pointer to the owner name. */
static const uint8_t ptr_answer[] = {
    0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x04, 0x5f, 0x69, 0x70, 0x70, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05, 0x6c,
    0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01, 0x00, 0x00, 0x11,
    0x94, 0x00, 0x0a, 0x07, 0x70, 0x72, 0x69, 0x6e, 0x74, 0x65, 0x72, 0xc0,
    0x0c,
};

/* A TXT answer for "t.local" with 2 bytes of data, a length byte of 5 and
 * "a"; "bcde", the rest of that string, lies past the record but inside the
 * packet. */
static const uint8_t long_txt_answer[] = {
    0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x74, 0x05, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x10, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x78, 0x00, 0x02, 0x05, 0x61, 0x62, 0x63, 0x64,
    0x65,
};

/* The question "_http._tcp.local" PTR IN, asking for a unicast reply. */
static const uint8_t question[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x05, 0x5f, 0x68, 0x74, 0x74, 0x70, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05,
    0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x80, 0x01,
};

/* Answers, uncompressed: PTR _http._tcp.local -> svc._http._tcp.local (TTL
 * 4500); then, with the cache-flush bit, SRV svc._http._tcp.local 0 0 8080
 * host.local (TTL 120), TXT svc._http._tcp.local "path=/" (TTL 4500), and
 * A 192.168.1.10 and AAAA fe80::1 for host.local (TTL 120). */
static const uint8_t answers[] = {
    0x00, 0x00, 0x84, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04,
    0x05, 0x5f, 0x68, 0x74, 0x74, 0x70, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05,
    0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x0c, 0x00, 0x01, 0x00, 0x00,
    0x11, 0x94, 0x00, 0x16, 0x03, 0x73, 0x76, 0x63, 0x05, 0x5f, 0x68, 0x74,
    0x74, 0x70, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05, 0x6c, 0x6f, 0x63, 0x61,
    0x6c, 0x00, 0x03, 0x73, 0x76, 0x63, 0x05, 0x5f, 0x68, 0x74, 0x74, 0x70,
    0x04, 0x5f, 0x74, 0x63, 0x70, 0x05, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00,
    0x00, 0x21, 0x80, 0x01, 0x00, 0x00, 0x00, 0x78, 0x00, 0x12, 0x00, 0x00,
    0x00, 0x00, 0x1f, 0x90, 0x04, 0x68, 0x6f, 0x73, 0x74, 0x05, 0x6c, 0x6f,
    0x63, 0x61, 0x6c, 0x00, 0x03, 0x73, 0x76, 0x63, 0x05, 0x5f, 0x68, 0x74,
    0x74, 0x70, 0x04, 0x5f, 0x74, 0x63, 0x70, 0x05, 0x6c, 0x6f, 0x63, 0x61,
    0x6c, 0x00, 0x00, 0x10, 0x80, 0x01, 0x00, 0x00, 0x11, 0x94, 0x00, 0x07,
    0x06, 0x70, 0x61, 0x74, 0x68, 0x3d, 0x2f, 0x04, 0x68, 0x6f, 0x73, 0x74,
    0x05, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x01, 0x80, 0x01, 0x00,
    0x00, 0x00, 0x78, 0x00, 0x04, 0xc0, 0xa8, 0x01, 0x0a, 0x04, 0x68, 0x6f,
    0x73, 0x74, 0x05, 0x6c, 0x6f, 0x63, 0x61, 0x6c, 0x00, 0x00, 0x1c, 0x80,
    0x01, 0x00, 0x00, 0x00, 0x78, 0x00, 0x10, 0xfe, 0x80, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
};

/* mdns_parse lists the records last first. */
static const char answers_json[] =
    "[{\"name\":\"host.local\",\"type\":\"AAAA\",\"class\":\"IN\","
    "\"data\":{\"address\":\"fe80::1\"}},"
    "{\"name\":\"host.local\",\"type\":\"A\",\"class\":\"IN\","
    "\"data\":{\"address\":\"192.168.1.10\"}},"
    "{\"name\":\"svc._http._tcp.local\",\"type\":\"TXT\",\"class\":\"IN\","
    "\"data\":{\"text\":[\"path=/\"]}},"
    "{\"name\":\"svc._http._tcp.local\",\"type\":\"SRV\",\"class\":\"IN\","
    "\"data\":{\"target\":\"host.local\",\"port\":8080,\"priority\":0,\"weight\":0}},"
    "{\"name\":\"_http._tcp.local\",\"type\":\"PTR\",\"class\":\"IN\","
    "\"data\":{\"domain\":\"svc._http._tcp.local\"}}]\n";

#ifdef _WIN32
/* The system's text for a code in UTF-8, which mdns_strerror gives on
 * Windows. */
static void system_message(int lookup, DWORD code, char *out, int size) {
  wchar_t text[256];
  const wchar_t *wide = text;
  int length = -1;
  if (lookup)
    wide = gai_strerrorW((int)code);
  else
    length = (int)FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM, NULL, code, 0, text, 256, NULL);
  memset(out, 0, size);
  WideCharToMultiByte(CP_UTF8, 0, wide, length, out, size - 1, NULL, NULL);
}
#endif

static void check_strerror(void) {
  char buf[256], expected[256];

  memset(buf, 0, sizeof buf);
#ifdef _WIN32
  errno = ERROR_FILE_NOT_FOUND;
  system_message(0, ERROR_FILE_NOT_FOUND, expected, sizeof expected);
#else
  errno = ENOENT;
  strcpy(expected, strerror(ENOENT));
#endif
  CHECK(mdns_strerror(STDERR_CODE, buf, sizeof buf) == 0);
  CHECK(expected[0] != '\0' && strcmp(buf, expected) == 0);

  memset(buf, 0, sizeof buf);
#ifdef _WIN32
  system_message(0, WSAECONNREFUSED, expected, sizeof expected);
  WSASetLastError(WSAECONNREFUSED); /* after system_message, which may reset it */
#else
  errno = EACCES;
  strcpy(expected, strerror(EACCES));
#endif
  CHECK(mdns_strerror(NETERR_CODE, buf, sizeof buf) == 0);
  CHECK(expected[0] != '\0' && strcmp(buf, expected) == 0);

  memset(buf, 0, sizeof buf);
#ifdef _WIN32
  errno = WSAHOST_NOT_FOUND;
  system_message(1, WSAHOST_NOT_FOUND, expected, sizeof expected);
#else
  errno = EAI_NONAME;
  strcpy(expected, gai_strerror(EAI_NONAME));
#endif
  CHECK(mdns_strerror(LKPERR_CODE, buf, sizeof buf) == 0);
  CHECK(expected[0] != '\0' && strcmp(buf, expected) == 0);

  strcpy(buf, "unchanged");
  CHECK(mdns_strerror(ERROR_CODE, buf, sizeof buf) == -1);
  CHECK(buf[0] == '\0');
  CHECK(mdns_strerror(STDERR_CODE, buf, 0) == -1);
}

static void check_parse(void) {
  struct mdns_hdr hdr;
  struct rr_entry *entries = NULL;

  memset(&hdr, 0, sizeof hdr);
  CHECK(mdns_parse(&hdr, &entries, ptr_answer, sizeof ptr_answer) == 0);
  CHECK(hdr.id == 0 && hdr.flags == (FLAG_QR | FLAG_AA));
  CHECK(hdr.num_qn == 0 && hdr.num_ans_rr == 1 && hdr.num_auth_rr == 0 && hdr.num_add_rr == 0);
  CHECK(entries != NULL);
  if (entries == NULL)
    return;
  CHECK(entries->next == NULL);
  CHECK(strcmp(entries->name, "_ipp._tcp.local") == 0);
  CHECK(entries->type == RR_PTR && entries->rr_class == RR_IN && entries->msbit == 0);
  CHECK(entries->ttl == 4500 && entries->data_len == 10);
  CHECK(strcmp(entries->data.PTR.domain, "printer._ipp._tcp.local") == 0);
  mdns_free(entries);

  /* Short and truncated packets are refused. */
  CHECK(mdns_parse(&hdr, &entries, ptr_answer, 12) == ERROR_CODE && entries == NULL);
  CHECK(mdns_parse(&hdr, &entries, ptr_answer, sizeof ptr_answer - 1) == ERROR_CODE);
  CHECK(entries == NULL);

  /* So is a TXT string longer than its record. */
  CHECK(mdns_parse(&hdr, &entries, long_txt_answer, sizeof long_txt_answer) == ERROR_CODE);
  CHECK(entries == NULL);
}

/* mdns_entries_print writes to stdout, which goes to a file from here on. */
static void check_print(const struct rr_entry *entries) {
  char path[600], text[1024];
  const char *dir = getenv("TMPDIR");
  FILE *in;
  size_t length;

  if (dir == NULL)
    dir = getenv("TEMP");
  if (dir == NULL || strlen(dir) > 500)
    dir = "/tmp";
  strcpy(path, dir);
  strcat(path, "/libmicrodns-print.txt");
  CHECK(freopen(path, "w", stdout) != NULL);
  mdns_entries_print(entries);
  fflush(stdout);
  in = fopen(path, "r");
  CHECK(in != NULL);
  if (in == NULL)
    return;
  length = fread(text, 1, sizeof text - 1, in);
  text[length] = '\0';
  fclose(in);
  CHECK(strcmp(text, answers_json) == 0);
}

static void check_write(void) {
  static const uint8_t ipv4[4] = {192, 168, 1, 10};
  static const uint8_t ipv6[16] = {0xfe, 0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
  struct rr_entry records[5], query, *parsed = NULL, *entry;
  struct rr_data_txt text;
  struct mdns_hdr hdr;
  uint8_t buf[512];
  size_t length = 1;
  int i;

  memset(&query, 0, sizeof query);
  query.name = "_http._tcp.local";
  query.type = RR_PTR;
  query.rr_class = RR_IN;
  query.msbit = 1;
  memset(&hdr, 0, sizeof hdr);
  hdr.num_qn = 1;
  CHECK(mdns_write(&hdr, &query, buf, sizeof buf, &length) == 0);
  CHECK(length == sizeof question && memcmp(buf, question, length) == 0);
  memset(&hdr, 0, sizeof hdr);
  CHECK(mdns_parse(&hdr, &parsed, buf, length) == 0);
  CHECK(hdr.num_qn == 1 && hdr.num_ans_rr == 0 && parsed != NULL);
  if (parsed != NULL) {
    CHECK(parsed->next == NULL && strcmp(parsed->name, "_http._tcp.local") == 0);
    CHECK(parsed->type == RR_PTR && parsed->rr_class == RR_IN && parsed->msbit == 1);
    mdns_free(parsed);
  }

  /* Neither an empty list nor a buffer too small for it is written. */
  CHECK(mdns_write(&hdr, NULL, buf, sizeof buf, &length) == ERROR_CODE && length == 0);
  CHECK(mdns_write(&hdr, &query, buf, 11, &length) == ERROR_CODE);
  CHECK(mdns_write(&hdr, &query, buf, 20, &length) == STDERR_CODE);

  memset(records, 0, sizeof records);
  memset(&text, 0, sizeof text);
  for (i = 0; i < 5; ++i) {
    records[i].rr_class = RR_IN;
    records[i].msbit = 1;
    records[i].ttl = 120;
    if (i < 4)
      records[i].next = &records[i + 1];
  }
  records[0].name = "_http._tcp.local";
  records[0].type = RR_PTR;
  records[0].msbit = 0;
  records[0].ttl = 4500;
  records[0].data.PTR.domain = "svc._http._tcp.local";
  records[1].name = "svc._http._tcp.local";
  records[1].type = RR_SRV;
  records[1].data.SRV.port = 8080;
  records[1].data.SRV.target = "host.local";
  records[2].name = "svc._http._tcp.local";
  records[2].type = RR_TXT;
  records[2].ttl = 4500;
  strcpy(text.txt, "path=/");
  records[2].data.TXT = &text;
  records[3].name = "host.local";
  records[3].type = RR_A;
  memcpy(&records[3].data.A.addr, ipv4, sizeof ipv4);
  records[4].name = "host.local";
  records[4].type = RR_AAAA;
  memcpy(&records[4].data.AAAA.addr, ipv6, sizeof ipv6);
  memset(&hdr, 0, sizeof hdr);
  hdr.flags = FLAG_QR | FLAG_AA;
  hdr.num_ans_rr = 1;
  hdr.num_add_rr = 4;
  CHECK(mdns_write(&hdr, records, buf, sizeof buf, &length) == 0);
  CHECK(length == sizeof answers && memcmp(buf, answers, length) == 0);

  memset(&hdr, 0, sizeof hdr);
  parsed = NULL;
  CHECK(mdns_parse(&hdr, &parsed, buf, length) == 0);
  CHECK(hdr.flags == (FLAG_QR | FLAG_AA) && hdr.num_ans_rr == 1 && hdr.num_add_rr == 4);
  for (i = 0, entry = parsed; entry != NULL; entry = entry->next)
    ++i;
  CHECK(i == 5);
  if (i != 5) {
    mdns_free(parsed);
    return;
  }
  entry = parsed;
  CHECK(entry->type == RR_AAAA && strcmp(entry->name, "host.local") == 0);
  CHECK(entry->rr_class == RR_IN && entry->msbit == 1 && entry->ttl == 120 && entry->data_len == 16);
  CHECK(strcmp(entry->data.AAAA.addr_str, "fe80::1") == 0);
  CHECK(memcmp(&entry->data.AAAA.addr, ipv6, sizeof ipv6) == 0);
  entry = entry->next;
  CHECK(entry->type == RR_A && strcmp(entry->name, "host.local") == 0);
  CHECK(entry->msbit == 1 && entry->ttl == 120 && entry->data_len == 4);
  CHECK(strcmp(entry->data.A.addr_str, "192.168.1.10") == 0);
  CHECK(memcmp(&entry->data.A.addr, ipv4, sizeof ipv4) == 0);
  entry = entry->next;
  CHECK(entry->type == RR_TXT && strcmp(entry->name, "svc._http._tcp.local") == 0);
  CHECK(entry->msbit == 1 && entry->ttl == 4500 && entry->data_len == 7);
  CHECK(entry->data.TXT != NULL && strcmp(entry->data.TXT->txt, "path=/") == 0);
  CHECK(entry->data.TXT != NULL && entry->data.TXT->next == NULL);
  entry = entry->next;
  CHECK(entry->type == RR_SRV && strcmp(entry->name, "svc._http._tcp.local") == 0);
  CHECK(entry->msbit == 1 && entry->ttl == 120 && entry->data_len == 18);
  CHECK(entry->data.SRV.priority == 0 && entry->data.SRV.weight == 0);
  CHECK(entry->data.SRV.port == 8080 && strcmp(entry->data.SRV.target, "host.local") == 0);
  entry = entry->next;
  CHECK(entry->type == RR_PTR && strcmp(entry->name, "_http._tcp.local") == 0);
  CHECK(entry->msbit == 0 && entry->ttl == 4500 && entry->data_len == 22);
  CHECK(strcmp(entry->data.PTR.domain, "svc._http._tcp.local") == 0);

  check_print(parsed);
  mdns_free(parsed);
}

int main(void) {
  check_strerror();
  check_parse();
  check_write();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  fputs("libmicrodns C consumer: ok\n", stderr);
  return 0;
}
