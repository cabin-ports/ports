/* The logging macros expand to nothing unless _DEBUG or LOGME_INRELEASE is
   defined (Logme/LogmeC.h). */
#define LOGME_INRELEASE
#include <Logme/LogmeC.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static const char log_name[] = "logme-c-test.log";

int main(void) {
  LogmeOutputFlags flags;
  LogmeCOverride once = LOGME_C_OVERRIDE_INIT;
  char error[256];
  char text[256];
  size_t size = 0;
  FILE *f;

  remove(log_name);

  CHECK(LogmeCreateChannel("c-test", LOGME_C_ENUM_VALUE(LEVEL_INFO)));
  LogmeRemoveChannelBackends("c-test");
  CHECK(LogmeAddFileBackend("c-test", log_name, 0, (size_t)1024 * 1024, 0, 3));
  /* Only the message and a line end. */
  flags.Value = 0;
  flags.Eol = 1;
  LogmeSetChannelFlags("c-test", flags);

  LogmeW_Ch("c-test", "warning %d", 7);
  /* Below the channel's filter level: not written. */
  LogmeD_Ch("c-test", "debug %d", 8);

  /* At most one message through this override. */
  once.MaxRepetitions = 1;
  LogmeI_ChOvr("c-test", &once, "override %d", 1);
  LogmeI_ChOvr("c-test", &once, "override %d", 2);
  CHECK(once.Repetitions == 1);

  LogmeSetChannelLevel("c-test", LOGME_C_ENUM_VALUE(LEVEL_ERROR));
  LogmeW_Ch("c-test", "warning %d", 9);
  LogmeE_Ch("c-test", "error %s", "kept");

  /* JsonCpp reports the syntax error. */
  error[0] = '\0';
  CHECK(!LogmeLoadConfiguration("{", NULL, error, sizeof error));
  CHECK(error[0] != '\0');
  CHECK(strcmp(error, "JSON configuration support is not enabled") != 0);

  LogmeFlushChannel("c-test");
  LogmeShutdown();

  f = fopen(log_name, "rb");
  CHECK(f != NULL);
  if (f) {
    size = fread(text, 1, sizeof text - 1, f);
    fclose(f);
  }
  text[size] = '\0';
  CHECK(strcmp(text, "warning 7\noverride 1\nerror kept\n") == 0);
  if (strcmp(text, "warning 7\noverride 1\nerror kept\n") != 0)
    fprintf(stderr, "log file holds: [%s]\n", text);

  remove(log_name);
  return failures != 0;
}
