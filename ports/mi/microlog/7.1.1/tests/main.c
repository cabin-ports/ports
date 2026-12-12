#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ulog.h"

static int failures;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, \
              #cond);                                                  \
      failures++;                                                      \
    }                                                                  \
  } while (0)

/* The default build has a single output, stdout, so read it back from a file. */
static char path[600];

static void redirect_stdout(void) {
  const char *dir = getenv("TMPDIR");
  if (dir == NULL) dir = getenv("TEMP");
  if (dir == NULL || strlen(dir) > 500) dir = "/tmp";
  strcpy(path, dir);
  strcat(path, "/microlog-test.txt");
  CHECK(freopen(path, "w", stdout) != NULL);
}

static void read_output(char *text, size_t size) {
  FILE *in;
  size_t length = 0;
  fflush(stdout);
  in = fopen(path, "r");
  CHECK(in != NULL);
  if (in != NULL) {
    length = fread(text, 1, size - 1, in);
    fclose(in);
  }
  text[length] = '\0';
}

int main(void) {
  char text[1024];
  char expect[1024];
  int line_info, line_error;
  ulog_level level = ULOG_LEVEL_FATAL;

  /* Default level names (INFO and WARN are padded), FATAL, an invalid level. */
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_TRACE), "TRACE") == 0);
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_DEBUG), "DEBUG") == 0);
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_INFO), "INFO ") == 0);
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_WARN), "WARN ") == 0);
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_ERROR), "ERROR") == 0);
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_FATAL), "FATAL") == 0);
  CHECK(strcmp(ulog_level_to_string(ULOG_LEVEL_TOTAL), "?") == 0);

  /* Output level: stdout only; an invalid level is refused. */
  CHECK(ulog_output_level_get(ULOG_OUTPUT_STDOUT, &level) == ULOG_STATUS_OK);
  CHECK(level == ULOG_LEVEL_TRACE);
  CHECK(ulog_output_level_set(ULOG_OUTPUT_STDOUT, ULOG_LEVEL_TOTAL) ==
        ULOG_STATUS_INVALID_ARGUMENT);
  CHECK(ulog_output_level_set_all(ULOG_LEVEL_WARN) == ULOG_STATUS_OK);
  CHECK(ulog_output_level_get(ULOG_OUTPUT_STDOUT, &level) == ULOG_STATUS_OK);
  CHECK(level == ULOG_LEVEL_WARN);
  CHECK(ulog_output_level_set(ULOG_OUTPUT_STDOUT, ULOG_LEVEL_INFO) ==
        ULOG_STATUS_OK);

  /* With the INFO filter DEBUG is dropped and INFO and above are kept. */
  redirect_stdout();
  ulog_debug("dropped %d", 1);
  line_info = __LINE__ + 1;
  ulog_info("x=%d s=%s", 42, "ok");
  line_error = __LINE__ + 1;
  ulog_error("code %u", 7u);
  /* A level past the last one is dropped instead of indexing the tables. */
  ulog(ULOG_LEVEL_TOTAL, "dropped");
  read_output(text, sizeof text);
  /* The level name (padded to five characters), source location, message. */
  sprintf(expect, "INFO  %s:%d: x=42 s=ok\nERROR %s:%d: code 7\n", __FILE__,
          line_info, __FILE__, line_error);
  CHECK(strcmp(text, expect) == 0);

  CHECK(ulog_cleanup() == ULOG_STATUS_OK);
  CHECK(ulog_output_level_get(ULOG_OUTPUT_STDOUT, &level) == ULOG_STATUS_OK);
  CHECK(level == ULOG_LEVEL_TRACE);

  remove(path);
  return failures == 0 ? 0 : 1;
}
