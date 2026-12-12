// Socket-free checks: srt_create_socket opens no system socket before bind.
#include <srt/srt.h>
#include <srt/udt.h>

#include <cstdio>
#include <string>

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                    \
    }                                                              \
  } while (0)

static int last_level = -1;
static std::string last_message;

static void on_log(void*, int level, const char*, int, const char*,
                   const char* message) {
  last_level = level;
  last_message = message;
}

static int set_int(SRTSOCKET s, SRT_SOCKOPT opt, int value) {
  return UDT::setsockopt(s, 0, opt, &value, sizeof value);
}

static int get_int(SRTSOCKET s, SRT_SOCKOPT opt) {
  int value = -1;
  int len = sizeof value;
  return UDT::getsockopt(s, 0, opt, &value, &len) == 0 ? value : -1;
}

int main() {
  CHECK(UDT::startup() == 0);
  CHECK(std::string(SRT_VERSION_STRING) == "1.5.7");
  CHECK(srt_getversion() == SRT_MAKE_VERSION(1, 5, 7));

  srt::setloghandler(NULL, on_log);
  srt::setlogflags(SRT_LOGF_DISABLE_TIME | SRT_LOGF_DISABLE_THREADNAME |
                   SRT_LOGF_DISABLE_EOL);

  const SRTSOCKET s = srt_create_socket();
  CHECK(s != UDT::INVALID_SOCK);
  CHECK(UDT::getsockstate(s) == SRTS_INIT);

  // AES key lengths: 0 (default), 16, 24 or 32 bytes.
  CHECK(set_int(s, SRTO_PBKEYLEN, 24) == 0);
  CHECK(get_int(s, SRTO_PBKEYLEN) == 24);
  CHECK(set_int(s, SRTO_PBKEYLEN, 7) == UDT::ERROR);
  CHECK(UDT::getlasterror_code() == SRT_EINVPARAM);
  CHECK(std::string(UDT::getlasterror_desc()) ==
        "Operation not supported: Bad parameters");
  CHECK(last_level == LOG_ERR);
  CHECK(last_message.find("Invalid value for option SRTO_PBKEYLEN: 7") !=
        std::string::npos);
  CHECK(get_int(s, SRTO_PBKEYLEN) == 24);

  // Passphrases take 10 to 80 bytes; a build without encryption takes none.
  const std::string pass(81, 'p');
  CHECK(UDT::setsockopt(s, 0, SRTO_PASSPHRASE, pass.data(), 9) == UDT::ERROR);
  CHECK(UDT::setsockopt(s, 0, SRTO_PASSPHRASE, pass.data(), 10) == 0);
  CHECK(UDT::setsockopt(s, 0, SRTO_PASSPHRASE, pass.data(), 81) == UDT::ERROR);

  // SRTO_LATENCY sets both directions.
  CHECK(set_int(s, SRTO_LATENCY, 250) == 0);
  CHECK(get_int(s, SRTO_RCVLATENCY) == 250);
  CHECK(get_int(s, SRTO_PEERLATENCY) == 250);
  CHECK(set_int(s, SRTO_LATENCY, -1) == UDT::ERROR);

  CHECK(UDT::close(s) == 0);
  CHECK(UDT::cleanup() == 0);
  std::puts("srt ok");
  return 0;
}
