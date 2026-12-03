/* C consumer: parse a configuration string, read each value type, and report
 * a syntax error with its line. */
#include <libconfig.h>

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check(int ok, const char* what, int line) {
  if (!ok) {
    fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
    ++failures;
  }
}
#define CHECK(cond) check((cond), #cond, __LINE__)

int main(void) {
  config_t cfg;
  config_init(&cfg);

  CHECK(config_read_string(&cfg,
                           "a = 42;\n"
                           "b = 3.5;\n"
                           "s = \"hi\";\n"
                           "arr = [1, 2, 3];\n"
                           "grp = { x = 0x10L; flag = true; };\n") == CONFIG_TRUE);

  int i = 0;
  CHECK(config_lookup_int(&cfg, "a", &i) == CONFIG_TRUE && i == 42);

  double d = 0;
  CHECK(config_lookup_float(&cfg, "b", &d) == CONFIG_TRUE && d == 3.5);

  const char* s = NULL;
  CHECK(config_lookup_string(&cfg, "s", &s) == CONFIG_TRUE && s && strcmp(s, "hi") == 0);

  config_setting_t* arr = config_lookup(&cfg, "arr");
  CHECK(arr && config_setting_type(arr) == CONFIG_TYPE_ARRAY);
  CHECK(arr && config_setting_length(arr) == 3);
  CHECK(arr && config_setting_get_int_elem(arr, 0) == 1);
  CHECK(arr && config_setting_get_int_elem(arr, 2) == 3);

  long long x = 0;
  CHECK(config_lookup_int64(&cfg, "grp.x", &x) == CONFIG_TRUE && x == 16);
  int flag = 0;
  CHECK(config_lookup_bool(&cfg, "grp.flag", &flag) == CONFIG_TRUE && flag == 1);
  CHECK(config_lookup(&cfg, "grp.missing") == NULL);
  config_destroy(&cfg);

  config_init(&cfg);
  CHECK(config_read_string(&cfg, "a = 1;\nb = ;\n") == CONFIG_FALSE);
  CHECK(config_error_type(&cfg) == CONFIG_ERR_PARSE);
  CHECK(config_error_line(&cfg) == 2);
  config_destroy(&cfg);

  CHECK(LIBCONFIG_VER_MAJOR == 1 && LIBCONFIG_VER_MINOR == 8 && LIBCONFIG_VER_REVISION == 3);

  if (failures) return 1;
  puts("libconfig C ok");
  return 0;
}
