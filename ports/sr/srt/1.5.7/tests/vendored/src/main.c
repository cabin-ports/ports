#include <srt/srt.h>

#include <openssl/crypto.h>

#include <stdio.h>

int main(void) {
  char pass[] = "0123456789";
  SRTSOCKET s;
  if (srt_startup() != 0 || OPENSSL_version_major() != 4) {
    return 1;
  }
  s = srt_create_socket();
  if (s == SRT_INVALID_SOCK ||
      srt_setsockflag(s, SRTO_PASSPHRASE, pass, 10) != 0 ||
      srt_close(s) != 0 || srt_cleanup() != 0) {
    return 1;
  }
  puts("srt vendored ok");
  return 0;
}
