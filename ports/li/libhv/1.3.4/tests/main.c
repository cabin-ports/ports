/* libc headers first: on glibc they need the _GNU_SOURCE the package exports. */
#include <stdio.h>
#include <string.h>

#include "hv.h"
#include "hloop.h"
#include "hssl.h"
#include "base64.h"
#include "md5.h"
#include "sha1.h"
#include "httpdef.h"
#include "wsdef.h"

static int failures = 0;
#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

static void encodings(void) {
  char b64[16] = {0};
  unsigned char raw[16] = {0};
  CHECK(hv_base64_encode((const unsigned char*)"hello", 5, b64) == 8);
  CHECK(strcmp(b64, "aGVsbG8=") == 0);
  CHECK(hv_base64_decode(b64, 8, raw) == 5);
  CHECK(memcmp(raw, "hello", 5) == 0);

  char hex[41];
  hv_md5_hex((unsigned char*)"abc", 3, hex, sizeof(hex));
  CHECK(strcmp(hex, "900150983cd24fb0d6963f7d28e17f72") == 0);
  hv_sha1_hex((unsigned char*)"abc", 3, hex, sizeof(hex));
  CHECK(strcmp(hex, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0);

  /* RFC 6455, section 1.3. */
  char accept[64] = {0};
  ws_encode_key("dGhlIHNhbXBsZSBub25jZQ==", accept);
  CHECK(strcmp(accept, "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=") == 0);
}

static void base(void) {
  CHECK(version_atoi("v1.3.4") == 0x010304);
  CHECK(hv_strstartswith("libhv", "lib"));
  CHECK(hv_strendswith("libhv", "hv"));
  CHECK(!hv_strcontains("libhv", "xyz"));
  char s[] = "abc";
  CHECK(strcmp(hv_strreverse(s), "cba") == 0);
  /* hbase.h supplies strlcpy and strlcat where the C library has none. */
  char dst[6];
  strlcpy(dst, "abcdef", 4);
  strlcat(dst, "xyz", sizeof(dst));
  CHECK(strcmp(dst, "abcxy") == 0);

  char buf[GMTIME_FMT_BUFLEN];
  CHECK(strcmp(gmtime_fmt(1700000000, buf), "Tue, 14 Nov 2023 22:13:20 GMT") == 0);
  CHECK(days_of_month(2, 2024) == 29);
  CHECK(days_of_month(2, 2023) == 28);
  datetime_t dt = {2024, 2, 28, 0, 0, 0, 0};
  datetime_future(&dt, 2);
  CHECK(dt.year == 2024 && dt.month == 3 && dt.day == 1);
  CHECK(month_atoi("Nov") == 11);

  CHECK(strcmp(http_status_str(HTTP_STATUS_NOT_FOUND), "Not Found") == 0);
  CHECK(http_method_enum("POST") == HTTP_POST);
  CHECK(http_content_type_enum("application/json") == APPLICATION_JSON);
  CHECK(strcmp(http_content_type_str_by_suffix("html"), "text/html") == 0);
}

/* The backends hssl.h and iowatcher.h pick for each system. */
static void backends(void) {
#if defined(_WIN32)
  CHECK(strcmp(hssl_backend(), "schannel") == 0);
  CHECK(strcmp(hio_engine(), "epoll") == 0); /* wepoll */
#elif defined(__APPLE__)
  CHECK(strcmp(hssl_backend(), "appletls") == 0);
  CHECK(strcmp(hio_engine(), "kqueue") == 0);
#elif defined(__linux__)
  CHECK(strcmp(hssl_backend(), "nossl") == 0);
  CHECK(strcmp(hio_engine(), "epoll") == 0);
#endif
}

static void on_timer(htimer_t* timer) {
  ++*(int*)hevent_userdata(timer);
}

/* A repeating timer, driven by hloop_process_events, which opens nothing. */
static void timers(void) {
  hloop_t* loop = hloop_new(0);
  CHECK(loop != NULL);
  int calls = 0;
  htimer_t* timer = htimer_add(loop, on_timer, 10, 2);
  hevent_set_userdata(timer, &calls);
  CHECK(hloop_ntimers(loop) == 1);
  for (int i = 0; i < 500 && calls < 2; ++i) {
    hloop_process_events(loop, 10);
  }
  CHECK(calls == 2);
  CHECK(hloop_ntimers(loop) == 0);
  hloop_free(&loop);
  CHECK(loop == NULL);
}

/* No sockets: hloop_run, which alone runs idles, opens a socket pair on Windows. */
#ifndef _WIN32
static void on_idle(hidle_t* idle) {
  ++*(int*)hevent_userdata(idle);
}

/* The loop quits by itself once its timer and idle are spent. */
static void run(void) {
  int timer_calls = 0;
  int idle_calls = 0;
  hloop_t* loop = hloop_new(HLOOP_FLAG_QUIT_WHEN_NO_ACTIVE_EVENTS);
  htimer_t* timer = htimer_add(loop, on_timer, 20, 1);
  hevent_set_userdata(timer, &timer_calls);
  hidle_t* idle = hidle_add(loop, on_idle, 3);
  hevent_set_userdata(idle, &idle_calls);
  CHECK(hloop_nidles(loop) == 1);
  CHECK(hloop_run(loop) == 0);
  CHECK(timer_calls == 1);
  CHECK(idle_calls == 3);
  CHECK(hloop_ntimers(loop) == 0);
  CHECK(hloop_nidles(loop) == 0);
  hloop_free(&loop);
}
#endif

int main(void) {
  encodings();
  base();
  backends();
  timers();
#ifndef _WIN32
  run();
#endif
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  return 0;
}
