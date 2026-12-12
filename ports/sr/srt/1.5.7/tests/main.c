/* Socket-free checks: srt_create_socket opens no system socket before bind. */
#include <srt/srt.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond);   \
      return 1;                                                    \
    }                                                              \
  } while (0)

static int last_level = -1;
static char last_message[512];

static void on_log(void *opaque, int level, const char *file, int line,
                   const char *area, const char *message) {
  (void)opaque;
  (void)file;
  (void)line;
  (void)area;
  last_level = level;
  strncpy(last_message, message, sizeof last_message - 1);
}

static int set_int(SRTSOCKET s, SRT_SOCKOPT opt, int value) {
  return srt_setsockflag(s, opt, &value, sizeof value);
}

int main(void) {
  SRTSOCKET s;
  int value, len;
  char buf[96];

  CHECK(srt_startup() == 0);
  CHECK(srt_getversion() == 0x010507);
  CHECK(SRT_VERSION_VALUE == 0x010507);
  CHECK(strcmp(SRT_VERSION_STRING, "1.5.7") == 0);

  srt_setloghandler(NULL, on_log);
  srt_setlogflags(SRT_LOGF_DISABLE_TIME | SRT_LOGF_DISABLE_THREADNAME |
                  SRT_LOGF_DISABLE_EOL);

  s = srt_create_socket();
  CHECK(s != SRT_INVALID_SOCK);
  CHECK(srt_getsockstate(s) == SRTS_INIT);

  /* AES key lengths: 0 (default), 16, 24 or 32 bytes. */
  CHECK(set_int(s, SRTO_PBKEYLEN, 20) == SRT_ERROR);
  CHECK(srt_getlasterror(NULL) == SRT_EINVPARAM);
  CHECK(strcmp(srt_getlasterror_str(), "Operation not supported: Bad parameters") == 0);
  CHECK(last_level == LOG_ERR);
  CHECK(strstr(last_message, "Invalid value for option SRTO_PBKEYLEN: 20") != NULL);
  CHECK(set_int(s, SRTO_PBKEYLEN, 32) == 0);
  value = 0;
  len = sizeof value;
  CHECK(srt_getsockflag(s, SRTO_PBKEYLEN, &value, &len) == 0);
  CHECK(value == 32 && len == (int)sizeof value);

  /* Passphrases take 10 to 80 bytes; a build without encryption takes none. */
  memset(buf, 'p', sizeof buf);
  CHECK(srt_setsockflag(s, SRTO_PASSPHRASE, buf, 9) == SRT_ERROR);
  CHECK(srt_getlasterror(NULL) == SRT_EINVPARAM);
  CHECK(srt_setsockflag(s, SRTO_PASSPHRASE, buf, 10) == 0);
  CHECK(srt_setsockflag(s, SRTO_PASSPHRASE, buf, 80) == 0);
  CHECK(srt_setsockflag(s, SRTO_PASSPHRASE, buf, 81) == SRT_ERROR);

  CHECK(srt_setsockflag(s, SRTO_STREAMID, "#!::r=live", 10) == 0);
  len = sizeof buf;
  CHECK(srt_getsockflag(s, SRTO_STREAMID, buf, &len) == 0);
  CHECK(len == 10 && strcmp(buf, "#!::r=live") == 0);

  CHECK(srt_close(s) == 0);
  CHECK(srt_cleanup() == 0);
  puts("srt ok");
  return 0;
}
