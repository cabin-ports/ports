/* log.c: stderr output with level and quiet filtering, callbacks and a file sink. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <log.h>

static int failures = 0;

/* Failures go to stdout: stderr is redirected below. */
static void check(int ok, int line, const char *what) {
  if (!ok) {
    fprintf(stdout, "main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(cond) check((cond) != 0, __LINE__, #cond)

typedef struct {
  int calls;
  int level;
  int line;
  int has_time;
  const char *file;
  const char *fmt;
  void *udata;
  char msg[64];
} Record;

static void record(log_Event *ev) {
  Record *r = (Record *)ev->udata;
  ++r->calls;
  r->level = ev->level;
  r->line = ev->line;
  r->file = ev->file;
  r->fmt = ev->fmt;
  r->has_time = ev->time != NULL;
  vsnprintf(r->msg, sizeof(r->msg), ev->fmt, ev->ap);
}

static void slurp(const char *path, char *buf, size_t size) {
  FILE *f = fopen(path, "r");
  size_t n = 0;
  if (f) {
    n = fread(buf, 1, size - 1, f);
    fclose(f);
  }
  buf[n] = '\0';
}

static int count_lines(const char *s) {
  int n = 0;
  for (; *s; ++s) {
    if (*s == '\n') ++n;
  }
  return n;
}

int main(void) {
  const char *tmp = getenv("TMPDIR");
  char err_path[512];
  char fp_path[512];
  char buf[4096];
  char expect[1024];
  Record all = {0};
  Record high = {0};
  FILE *fp;
  int line;

  if (!tmp) tmp = getenv("TEMP");
  if (!tmp) tmp = getenv("TMP");
  if (!tmp) tmp = "/tmp";
  snprintf(err_path, sizeof(err_path), "%s/log-c-test-stderr.log", tmp);
  snprintf(fp_path, sizeof(fp_path), "%s/log-c-test-file.log", tmp);

  CHECK(strcmp(LOG_VERSION, "0.1.0") == 0);
  CHECK(strcmp(log_level_string(LOG_TRACE), "TRACE") == 0);
  CHECK(strcmp(log_level_string(LOG_DEBUG), "DEBUG") == 0);
  CHECK(strcmp(log_level_string(LOG_INFO), "INFO") == 0);
  CHECK(strcmp(log_level_string(LOG_WARN), "WARN") == 0);
  CHECK(strcmp(log_level_string(LOG_ERROR), "ERROR") == 0);
  CHECK(strcmp(log_level_string(LOG_FATAL), "FATAL") == 0);

  /* Level and quiet filter the stderr output only. */
  /* A failed freopen leaves stderr closed, so stop rather than log. */
  if (!freopen(err_path, "w", stderr)) return 2;
  log_set_level(LOG_WARN);
  log_info("below %d", 1);
  slurp(err_path, buf, sizeof(buf));
  CHECK(buf[0] == '\0');
  line = __LINE__ + 1;
  log_warn("shown %s %d", "x", 7);
  slurp(err_path, buf, sizeof(buf));
  snprintf(expect, sizeof(expect), " WARN  %s:%d: shown x 7\n", __FILE__, line);
  CHECK(strstr(buf, expect) != NULL);
  CHECK(count_lines(buf) == 1);
  log_set_quiet(1);
  log_error("quiet");
  slurp(err_path, buf, sizeof(buf));
  CHECK(count_lines(buf) == 1);
  log_set_quiet(0);
  log_set_level(LOG_TRACE);
  log_trace("again");
  slurp(err_path, buf, sizeof(buf));
  CHECK(count_lines(buf) == 2);
  log_set_quiet(1);

  /* Callbacks and a file sink take messages at or above their own level. */
  fp = fopen(fp_path, "w+");
  CHECK(fp != NULL);
  CHECK(log_add_callback(record, &all, LOG_TRACE) == 0);
  CHECK(log_add_callback(record, &high, LOG_ERROR) == 0);
  CHECK(log_add_fp(fp, LOG_WARN) == 0);

  log_debug("debug %d", 1);
  CHECK(all.calls == 1 && high.calls == 0);
  CHECK(all.level == LOG_DEBUG);
  CHECK(strcmp(all.msg, "debug 1") == 0);

  log_info("hello");
  log_warn("warn");
  CHECK(all.calls == 3 && high.calls == 0);

  line = __LINE__ + 1;
  log_error("code %d %s", 42, "x");
  CHECK(all.calls == 4 && high.calls == 1);
  CHECK(high.level == LOG_ERROR);
  CHECK(high.line == line);
  CHECK(strcmp(high.file, __FILE__) == 0);
  CHECK(strcmp(high.fmt, "code %d %s") == 0);
  CHECK(strcmp(high.msg, "code 42 x") == 0);
  CHECK(high.has_time);

  log_fatal("fatal");
  CHECK(all.calls == 5 && high.calls == 2);
  CHECK(high.level == LOG_FATAL);

  fflush(fp);
  fclose(fp);
  slurp(fp_path, buf, sizeof(buf));
  CHECK(count_lines(buf) == 3);
  CHECK(strstr(buf, " WARN  ") != NULL);
  CHECK(strstr(buf, " ERROR ") != NULL);
  CHECK(strstr(buf, ": code 42 x\n") != NULL);
  CHECK(strstr(buf, " FATAL ") != NULL);
  CHECK(strstr(buf, " INFO ") == NULL);
  /* The sink's timestamp is YYYY-MM-DD HH:MM:SS. */
  CHECK(buf[4] == '-' && buf[7] == '-' && buf[10] == ' ' && buf[13] == ':' && buf[16] == ':');

  remove(fp_path);
  fclose(stderr);
  remove(err_path);
  return failures == 0 ? 0 : 1;
}
