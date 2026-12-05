// Behaviour that needs no socket: URL parsing, AMF encoding and decoding,
// logging, and a session that is set up but never connected.
#include <librtmp/rtmp.h>
#include <librtmp/amf.h>
#include <librtmp/log.h>
#include <librtmp/http.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define CHECK(cond)                                                \
  do {                                                             \
    if (!(cond)) {                                                 \
      std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                    \
    }                                                              \
  } while (0)

static int log_calls;
static int log_level;
static char log_text[256];

static void capture(int level, const char *fmt, va_list args) {
  ++log_calls;
  log_level = level;
  std::vsnprintf(log_text, sizeof log_text, fmt, args);
}

static int aval_is(const AVal *v, const char *s) {
  return v->av_len == static_cast<int>(std::strlen(s)) &&
         std::memcmp(v->av_val, s, v->av_len) == 0;
}

static int logging() {
  static const uint8_t bytes[] = {0x00, 0x0c, 0xab};

  CHECK(RTMP_LogGetLevel() == RTMP_LOGERROR);
  RTMP_LogSetCallback(capture);
  RTMP_LogSetLevel(RTMP_LOGWARNING);
  CHECK(RTMP_LogGetLevel() == RTMP_LOGWARNING);
  CHECK(RTMP_debuglevel == RTMP_LOGWARNING);

  RTMP_Log(RTMP_LOGINFO, "hidden");
  CHECK(log_calls == 0);
  RTMP_Log(RTMP_LOGWARNING, "%s=%d", "port", 1935);
  CHECK(log_calls == 1 && log_level == RTMP_LOGWARNING);
  CHECK(std::strcmp(log_text, "port=1935") == 0);

  RTMP_LogHex(RTMP_LOGERROR, bytes, sizeof bytes);
  CHECK(log_calls == 2 && log_level == RTMP_LOGERROR);
  CHECK(std::strcmp(log_text, "00 0c ab ") == 0);
  return 0;
}

static int amf_values() {
  static const unsigned char number[] = {0x00, 0x40, 0x0c, 0, 0, 0, 0, 0, 0};
  static const unsigned char string[] = {0x02, 0x00, 0x04, 'l', 'i', 'v', 'e'};
  static const unsigned char named[] = {0x00, 0x03, 'a', 'p', 'p', 0x02,
                                        0x00, 0x04, 'l', 'i', 'v', 'e'};
  char name_text[] = "app";
  char value_text[] = "live";
  AVal name, value, decoded;
  char buf[32];
  char *end = buf + sizeof buf;
  name.av_val = name_text;
  name.av_len = 3;
  value.av_val = value_text;
  value.av_len = 4;

  CHECK(AMF_EncodeNumber(buf, end, 3.5) == buf + 9);
  CHECK(std::memcmp(buf, number, sizeof number) == 0);
  CHECK(AMF_DecodeNumber(buf + 1) == 3.5);
  CHECK(AMF_EncodeNumber(buf, buf + 8, 3.5) == NULL);

  CHECK(AMF_EncodeString(buf, end, &value) == buf + 7);
  CHECK(std::memcmp(buf, string, sizeof string) == 0);
  AMF_DecodeString(buf + 1, &decoded);
  CHECK(decoded.av_val == buf + 3 && aval_is(&decoded, "live"));

  CHECK(AMF_EncodeNamedString(buf, end, &name, &value) == buf + 12);
  CHECK(std::memcmp(buf, named, sizeof named) == 0);

  CHECK(AMF_EncodeBoolean(buf, end, 7) == buf + 2);
  CHECK(buf[0] == AMF_BOOLEAN && buf[1] == 0x01 && AMF_DecodeBoolean(buf + 1));

  CHECK(AMF_EncodeInt24(buf, end, 0x123456) == buf + 3);
  CHECK(std::memcmp(buf, "\x12\x34\x56", 3) == 0);
  CHECK(AMF_DecodeInt24(buf) == 0x123456u);
  CHECK(AMF_EncodeInt32(buf, end, 0x01020304) == buf + 4);
  CHECK(std::memcmp(buf, "\x01\x02\x03\x04", 4) == 0);
  CHECK(AMF_DecodeInt32(buf) == 0x01020304u);
  CHECK(AMF_DecodeInt16(buf + 2) == 0x0304);
  return 0;
}

static int amf_object() {
  static const unsigned char encoded[] = {
      0x03,
      0x00, 0x03, 'a', 'p', 'p', 0x02, 0x00, 0x04, 'l', 'i', 'v', 'e',
      0x00, 0x03, 'f', 'p', 's', 0x00, 0x40, 0x3e, 0, 0, 0, 0, 0, 0,
      0x00, 0x00, 0x09};
  char app_text[] = "app";
  char live_text[] = "live";
  char fps_text[] = "fps";
  AMFObject obj = {0, NULL};
  AMFObject decoded;
  AMFObjectProperty prop;
  AMFObjectProperty *found;
  AVal fps, text;
  char buf[64];
  fps.av_val = fps_text;
  fps.av_len = 3;

  std::memset(&prop, 0, sizeof prop);
  prop.p_name.av_val = app_text;
  prop.p_name.av_len = 3;
  prop.p_type = AMF_STRING;
  prop.p_vu.p_aval.av_val = live_text;
  prop.p_vu.p_aval.av_len = 4;
  AMF_AddProp(&obj, &prop);
  std::memset(&prop, 0, sizeof prop);
  AMFProp_SetName(&prop, &fps);
  prop.p_type = AMF_NUMBER;
  prop.p_vu.p_number = 30.0;
  AMF_AddProp(&obj, &prop);
  CHECK(AMF_CountProp(&obj) == 2);

  CHECK(AMF_Encode(&obj, buf, buf + sizeof buf) == buf + sizeof encoded);
  CHECK(std::memcmp(buf, encoded, sizeof encoded) == 0);
  AMF_Reset(&obj);
  CHECK(AMF_CountProp(&obj) == 0);

  const int size = static_cast<int>(sizeof encoded) - 1;
  CHECK(AMF_Decode(&decoded, buf + 1, size, TRUE) == size);
  CHECK(AMF_CountProp(&decoded) == 2);
  found = AMF_GetProp(&decoded, NULL, 0);
  CHECK(AMFProp_GetType(found) == AMF_STRING);
  AMFProp_GetName(found, &text);
  CHECK(aval_is(&text, "app"));
  AMFProp_GetString(found, &text);
  CHECK(aval_is(&text, "live"));
  found = AMF_GetProp(&decoded, &fps, -1);
  CHECK(AMFProp_GetType(found) == AMF_NUMBER);
  CHECK(AMFProp_GetNumber(found) == 30.0);
  CHECK(!AMFProp_IsValid(AMF_GetProp(&decoded, NULL, 2)));
  AMF_Reset(&decoded);
  return 0;
}

static int urls() {
  int protocol;
  unsigned int port;
  AVal host, playpath, app;

  CHECK(RTMP_ParseURL("rtmp://example.com:1935/live/stream", &protocol, &host,
                      &port, &playpath, &app));
  CHECK(protocol == RTMP_PROTOCOL_RTMP && port == 1935);
  CHECK(aval_is(&host, "example.com") && aval_is(&app, "live"));
  CHECK(aval_is(&playpath, "stream"));
  std::free(playpath.av_val);

  CHECK(RTMP_ParseURL("rtmpe://media.example.org/vod/clip.mp4", &protocol,
                      &host, &port, &playpath, &app));
  CHECK(protocol == RTMP_PROTOCOL_RTMPE && port == 0);
  CHECK(aval_is(&host, "media.example.org") && aval_is(&app, "vod"));
  CHECK(aval_is(&playpath, "mp4:clip"));
  std::free(playpath.av_val);

  log_calls = 0;
  CHECK(!RTMP_ParseURL("example.com/live", &protocol, &host, &port, &playpath,
                       &app));
  CHECK(log_calls == 1 && log_level == RTMP_LOGERROR);
  CHECK(std::strcmp(log_text, "RTMP URL: No :// in url!") == 0);
  return 0;
}

static int session() {
  char url[] = "rtmpt://example.com/live/stream live=1 timeout=10";
  RTMP *r = RTMP_Alloc();
  CHECK(r != NULL);
  RTMP_Init(r);
  CHECK(!RTMP_IsConnected(r) && r->Link.timeout == 30);

  CHECK(RTMP_SetupURL(r, url));
  CHECK(r->Link.protocol == RTMP_PROTOCOL_RTMPT && r->Link.port == 80);
  CHECK(aval_is(&r->Link.hostname, "example.com"));
  CHECK(aval_is(&r->Link.app, "live"));
  CHECK(aval_is(&r->Link.playpath, "stream"));
  CHECK(aval_is(&r->Link.tcUrl, "rtmpt://example.com/live"));
  CHECK((r->Link.lFlags & RTMP_LF_LIVE) && r->Link.timeout == 10);
  CHECK(!RTMP_IsConnected(r));

  RTMP_Close(r);
  RTMP_Free(r);
  return 0;
}

int main() {
  CHECK(RTMP_LibVersion() == 0x020300);
  CHECK(std::strcmp(RTMPProtocolStringsLower[RTMP_PROTOCOL_RTMPS], "rtmps") ==
        0);
  CHECK(logging() == 0);
  CHECK(amf_values() == 0);
  CHECK(amf_object() == 0);
  CHECK(urls() == 0);
  CHECK(session() == 0);
  std::puts("librtmp ok");
  return 0;
}
