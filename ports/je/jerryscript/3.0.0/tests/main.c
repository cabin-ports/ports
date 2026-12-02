/* The C consumer: script results with their exact numbers and UTF-8 bytes
 * (arithmetic, number formatting, Unicode case mapping, array methods,
 * JSON.stringify), a thrown value, native functions registered through
 * jerry-ext (one converting its argument with jerry-ext's transforms) and
 * jerry-ext's assert handler called from script, and the default port's
 * clock and time-zone offset read through Date. */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200112L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "jerryscript.h"
#include "jerryscript-ext/arg.h"
#include "jerryscript-ext/handlers.h"
#include "jerryscript-ext/properties.h"

static int failures = 0;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

static jerry_value_t eval(const char *source) {
  return jerry_eval((const jerry_char_t *) source, strlen(source), JERRY_PARSE_NO_OPTS);
}

static void check_number(const char *source, double expected, const char *what) {
  jerry_value_t result = eval(source);
  check(jerry_value_is_number(result) && jerry_value_as_number(result) == expected, what);
  jerry_value_free(result);
}

/* The result must be a string of exactly these UTF-8 bytes. */
static void check_string(const char *source, const char *expected, const char *what) {
  jerry_value_t result = eval(source);
  jerry_char_t buffer[64];
  jerry_size_t size = 0;
  int is_string = jerry_value_is_string(result);
  if (is_string) {
    size = jerry_string_to_buffer(result, JERRY_ENCODING_UTF8, buffer, sizeof buffer);
  }
  check(is_string && size == strlen(expected) && memcmp(buffer, expected, size) == 0, what);
  jerry_value_free(result);
}

static jerry_value_t twice(const jerry_call_info_t *call_info_p, const jerry_value_t args_p[],
                           const jerry_length_t args_count) {
  (void) call_info_p;
  if (args_count != 1 || !jerry_value_is_number(args_p[0])) {
    return jerry_throw_sz(JERRY_ERROR_TYPE, "twice takes one number");
  }
  return jerry_number(2.0 * jerry_value_as_number(args_p[0]));
}

/* to_byte(x): jerry-ext's argument transform coerces x to a number, clamps it
 * to 0..255 and rounds it half up; a missing argument throws. */
static jerry_value_t to_byte(const jerry_call_info_t *call_info_p, const jerry_value_t args_p[],
                             const jerry_length_t args_count) {
  uint8_t byte = 0;
  jerryx_arg_t mapping[1];
  jerry_value_t status;
  (void) call_info_p;
  mapping[0] = jerryx_arg_uint8(&byte, JERRYX_ARG_ROUND, JERRYX_ARG_CLAMP, JERRYX_ARG_COERCE, JERRYX_ARG_REQUIRED);
  status = jerryx_arg_transform_args(args_p, args_count, mapping, 1);
  if (jerry_value_is_exception(status)) {
    return status;
  }
  jerry_value_free(status);
  return jerry_number((double) byte);
}

int main(void) {
  jerry_value_t result;
  double host_seconds;

  jerry_init(JERRY_INIT_EMPTY);

  check_number("1 + 2 * 20", 41.0, "arithmetic");
  check_string("String(0.1 * 3) + ' ' + (255).toString(16)", "0.30000000000000004 ff",
               "number to string");
  /* U+03B1 U+03B2 upper-case to U+0391 U+0392. */
  check_string("'\\u03b1\\u03b2c'.toUpperCase() + [1, 2, 3].map(function (x) { return x * 2; }).join('-')",
               "\xce\x91\xce\x92" "C2-4-6", "case mapping and array methods");
  check_string("JSON.stringify({a: [1, 2], b: 'x\"y'})", "{\"a\":[1,2],\"b\":\"x\\\"y\"}",
               "JSON.stringify");

  result = eval("throw 6 * 7");
  check(jerry_value_is_exception(result), "throw gives an exception");
  result = jerry_exception_value(result, true);
  check(jerry_value_is_number(result) && jerry_value_as_number(result) == 42.0, "thrown value");
  jerry_value_free(result);

  check(jerryx_register_global("twice", twice), "jerryx_register_global");
  check(jerryx_register_global("assert", jerryx_handler_assert), "register jerryx_handler_assert");
  check_number("twice(20) + twice(0.5)", 41.0, "native function called from script");
  result = eval("assert(twice(3) === 6)");
  check(jerry_value_is_true(result), "jerryx_handler_assert");
  jerry_value_free(result);
  result = eval("twice('x')");
  check(jerry_value_is_exception(result), "native function throws");
  jerry_value_free(result);

  check(jerryx_register_global("to_byte", to_byte), "register to_byte");
  check_number("to_byte(300) + to_byte(-5) + to_byte('2.5') + to_byte(7.4)", 265.0,
               "jerryx_arg uint8 transform");
  result = eval("to_byte()");
  check(jerry_value_is_exception(result), "jerryx_arg required argument");
  jerry_value_free(result);

  host_seconds = (double) time(NULL);
  result = eval("Date.now() / 1000");
  check(jerry_value_is_number(result) && jerry_value_as_number(result) > host_seconds - 60 &&
            jerry_value_as_number(result) < host_seconds + 60,
        "Date.now from the port's clock");
  jerry_value_free(result);

#if !defined(_WIN32)
  /* Japan Standard Time, UTC+9 with no daylight saving time. */
  setenv("TZ", "JST-9", 1);
  tzset();
  check_number("new Date(0).getTimezoneOffset()", -540.0, "time-zone offset from the port");
  check_number("new Date(2024, 0, 1, 9).getTime()", 1704067200000.0, "local time to UTC");
#endif

  jerry_cleanup();
  if (failures == 0) {
    printf("ok\n");
  }
  return failures != 0;
}
