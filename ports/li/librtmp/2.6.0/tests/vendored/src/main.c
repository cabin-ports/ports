#include <librtmp/rtmp.h>

#include <openssl/crypto.h>

#include <stdio.h>

int main(void) {
  char url[] = "rtmps://example.com/live/stream";
  RTMP *r = RTMP_Alloc();
  if (r == NULL) {
    return 1;
  }
  RTMP_Init(r);
  if (!RTMP_SetupURL(r, url) || r->Link.protocol != RTMP_PROTOCOL_RTMPS ||
      r->Link.port != 443 || RTMP_LibVersion() != 0x020300 ||
      OPENSSL_version_major() != 4) {
    return 1;
  }
  RTMP_Free(r);
  puts("librtmp vendored ok");
  return 0;
}
