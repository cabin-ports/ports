/* nanojsonc from C++ (the header has no extern "C" block, so it is included
   inside one): parse an object, a nested object and an array, and the
   overflow errors, recording every callback as "error:key=value@parent;". */
#include <stdio.h>
#include <string.h>

extern "C" {
#include <nanojsonc/parser.h>
}

static int failures = 0;

static void check_str(const char *got, const char *want, int line) {
  if (strcmp(got, want) != 0) {
    fprintf(stderr, "main.cc:%d: got \"%s\", want \"%s\"\n", line, got, want);
    ++failures;
  }
}

#define CHECK_STR(got, want) check_str((got), (want), __LINE__)

static void record(enum NanoJSONCError error, const char *const key,
                   const char *const value, const char *const parentKey,
                   void *object) {
  char *log = static_cast<char *>(object);
  size_t used = strlen(log);
  snprintf(log + used, 2048 - used, "%d:%s=%s@%s;", static_cast<int>(error), key,
           value == NULL ? "<null>" : value, parentKey);
}

int main(void) {
  char log[2048];

  log[0] = '\0';
  nanojsonc_parse_object(
      "{\"name\": \"cabin\", \"n\": -42, \"h\": 6.5, \"ok\": true, \"z\": null}",
      NULL, log, record);
  CHECK_STR(log,
            "0:name=cabin@;0:n=-42@;0:h=6.5@;0:ok=true@;0:z=null@;");

  log[0] = '\0';
  nanojsonc_parse_object("{\"a\": {\"b\": 1}, \"l\": [true, \"x\"]}", "p", log,
                         record);
  CHECK_STR(log, "0:b=1@p[a];0:[0]=true@p[l];0:[1]=x@p[l];");

  log[0] = '\0';
  nanojsonc_parse_array("[1, \"two\", [3], {\"k\": 4}]", "arr", log, record);
  CHECK_STR(log, "0:[0]=1@arr;0:[1]=two@arr;0:[0]=3@arr[2];0:k=4@arr[3];");

  {
    char json[256];
    char expect[256];
    memset(json, 'k', sizeof json);
    memcpy(json, "{\"", 2);
    memcpy(json + 202, "\": 1}", 6);
    log[0] = '\0';
    nanojsonc_parse_object(json, NULL, log, record);
    snprintf(expect, sizeof expect, "1:%.*s=<null>@;", NANOJSONC_KEY_SIZE - 1,
             json + 2);
    CHECK_STR(log, expect);
  }

  CHECK_STR(nanojsonc_error_desc(NO_ERROR), "No error");
  CHECK_STR(nanojsonc_error_desc(VALUE_OVERFLOW),
            "Value length exceeds buffer size");

  return failures != 0;
}
