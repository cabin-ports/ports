/* Parses a buffer through every option kind the sections below use, checks
   the stored values, and checks that malformed input is rejected. */
#include <confuse.h>
#include <stdio.h>
#include <string.h>

static int failures;
static int errors;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__, #cond);     \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

static void count_error(cfg_t *cfg, const char *fmt, va_list ap) {
  (void)cfg;
  (void)fmt;
  (void)ap;
  ++errors;
}

static cfg_t *init(cfg_opt_t *opts) {
  cfg_t *cfg = cfg_init(opts, CFGF_NONE);
  CHECK(cfg != NULL);
  cfg_set_error_function(cfg, count_error);
  return cfg;
}

int main(void) {
  char empty[] = "{}", dflt[] = "x"; /* the CFG_* macros take char * */
  cfg_opt_t sec[] = {CFG_INT("k", 0, CFGF_NONE), CFG_END()};
  cfg_opt_t kv[] = {CFG_END()};
  cfg_opt_t opts[] = {
      CFG_INT("n", 0, CFGF_NONE),
      CFG_STR("name", dflt, CFGF_NONE),
      CFG_BOOL("on", cfg_false, CFGF_NONE),
      CFG_FLOAT_LIST("vals", empty, CFGF_NONE),
      CFG_INT_LIST("many", empty, CFGF_NONE),
      CFG_SEC("grp", sec, CFGF_MULTI | CFGF_TITLE),
      CFG_SEC("kv", kv, CFGF_KEYSTRVAL),
      CFG_END()};
  char text[1024] = "n = 42\nname = \"cabin\"\non = yes\nvals = {1.5, 2.5}\n"
                   "many = {";
  cfg_t *cfg = init(opts);
  cfg_t *g;
  int i;

  CHECK(strcmp(confuse_version, "3.4") == 0);

  /* A long list. */
  for (i = 0; i < 40; ++i) {
    char item[16];
    snprintf(item, sizeof item, "%s%d", i ? ", " : "", i * i);
    strcat(text, item);
  }
  strcat(text, "}\ngrp a { k = 7 }\ngrp b { k = 9 }\n"
                   "kv { alpha = \"1\"\n beta = \"2\"\n gamma = \"3\" }\n");

  CHECK(cfg_parse_buf(cfg, text) == CFG_SUCCESS);
  CHECK(errors == 0);
  CHECK(cfg_getint(cfg, "n") == 42);
  CHECK(strcmp(cfg_getstr(cfg, "name"), "cabin") == 0);
  CHECK(cfg_getbool(cfg, "on") == cfg_true);
  CHECK(cfg_size(cfg, "vals") == 2);
  CHECK(cfg_getnfloat(cfg, "vals", 0) == 1.5);
  CHECK(cfg_getnfloat(cfg, "vals", 1) == 2.5);
  CHECK(cfg_size(cfg, "many") == 40);
  CHECK(cfg_getnint(cfg, "many", 39) == 39 * 39);
  CHECK(cfg_size(cfg, "grp") == 2);
  g = cfg_gettsec(cfg, "grp", "b");
  CHECK(g != NULL && cfg_getint(g, "k") == 9);
  g = cfg_getnsec(cfg, "grp", 0);
  CHECK(strcmp(cfg_title(g), "a") == 0);
  CHECK(cfg_getint(g, "k") == 7);
  /* Keys no option declares, which CFGF_KEYSTRVAL adds as they appear. */
  g = cfg_getsec(cfg, "kv");
  CHECK(g != NULL && strcmp(cfg_getstr(g, "alpha"), "1") == 0);
  CHECK(g != NULL && strcmp(cfg_getstr(g, "gamma"), "3") == 0);
  cfg_free(cfg);

  /* A value of the wrong type, and an option nobody declared. */
  cfg = init(opts);
  CHECK(cfg_parse_buf(cfg, "n = abc\n") == CFG_PARSE_ERROR);
  CHECK(errors == 1);
  cfg_free(cfg);
  cfg = init(opts);
  CHECK(cfg_parse_buf(cfg, "zzz = 1\n") == CFG_PARSE_ERROR);
  CHECK(errors == 2);
  cfg_free(cfg);

  return failures ? 1 : 0;
}
