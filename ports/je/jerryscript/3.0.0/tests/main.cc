// The C++ consumer: script results with their exact numbers and UTF-8 bytes
// (arithmetic, Unicode special casing, array methods, JSON.stringify and
// JSON.parse), a thrown RangeError, native functions registered through
// jerry-ext (one converting its arguments with jerry-ext's transforms) and
// jerry-ext's assert handler called from script, and the default port's clock
// read through Date.
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "jerryscript.h"
#include "jerryscript-ext/handlers.h"
#include "jerryscript-ext/properties.h"

// cl rejects arg.impl.h's designated initializers in C++ before C++20 (C7555).
#if !defined(_MSC_VER) || defined(__clang__) || _MSVC_LANG >= 202002L
#define TEST_JERRYX_ARG 1
#include "jerryscript-ext/arg.h"
#endif

namespace {

int failures = 0;

void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

jerry_value_t eval(const std::string &source) {
  return jerry_eval(reinterpret_cast<const jerry_char_t *>(source.data()), source.size(),
                    JERRY_PARSE_NO_OPTS);
}

void check_number(const std::string &source, double expected, const char *what) {
  jerry_value_t result = eval(source);
  check(jerry_value_is_number(result) && jerry_value_as_number(result) == expected, what);
  jerry_value_free(result);
}

// The result must be a string of exactly these UTF-8 bytes.
void check_string(const std::string &source, const std::string &expected, const char *what) {
  jerry_value_t result = eval(source);
  std::string text;
  if (jerry_value_is_string(result)) {
    jerry_char_t buffer[64];
    jerry_size_t size = jerry_string_to_buffer(result, JERRY_ENCODING_UTF8, buffer, sizeof buffer);
    text.assign(reinterpret_cast<const char *>(buffer), size);
  }
  check(jerry_value_is_string(result) && text == expected, what);
  jerry_value_free(result);
}

// sum(a, b, ...) adds its number arguments.
jerry_value_t sum(const jerry_call_info_t *, const jerry_value_t args[], const jerry_length_t count) {
  double total = 0;
  for (jerry_length_t i = 0; i < count; ++i) {
    if (!jerry_value_is_number(args[i])) {
      return jerry_throw_sz(JERRY_ERROR_TYPE, "sum takes numbers");
    }
    total += jerry_value_as_number(args[i]);
  }
  return jerry_number(total);
}

#if TEST_JERRYX_ARG
// scale(value, factor = 1): jerry-ext's argument transforms take value as a
// number without coercion and factor coerced to an int32, floored and
// range-checked.
jerry_value_t scale(const jerry_call_info_t *, const jerry_value_t args[], const jerry_length_t count) {
  double value = 0;
  int32_t factor = 1;
  jerryx_arg_t mapping[] = {
    jerryx_arg_number(&value, JERRYX_ARG_NO_COERCE, JERRYX_ARG_REQUIRED),
    jerryx_arg_int32(&factor, JERRYX_ARG_FLOOR, JERRYX_ARG_NO_CLAMP, JERRYX_ARG_COERCE, JERRYX_ARG_OPTIONAL),
  };
  jerry_value_t status = jerryx_arg_transform_args(args, count, mapping, 2);
  if (jerry_value_is_exception(status)) {
    return status;
  }
  jerry_value_free(status);
  return jerry_number(value * factor);
}
#endif

}  // namespace

int main() {
  jerry_init(JERRY_INIT_EMPTY);

  check_number("(7 - 2) * 8 / 4", 10.0, "arithmetic");
  // U+00DF upper-cases to "SS" (SpecialCasing), U+00E9 to U+00C9.
  check_string("'stra\\u00dfe \\u00e9t\\u00e9'.toUpperCase()", "STRASSE \xc3\x89T\xc3\x89",
               "special casing");
  check_string("[3, 1, 2].sort().reverse().concat(['x']).join()", "3,2,1,x", "array methods");
  check_string("JSON.stringify([1, '\\u00e9', null, true, {k: 'v'}])",
               "[1,\"\xc3\xa9\",null,true,{\"k\":\"v\"}]", "JSON.stringify");
  check_number("JSON.parse('{\"k\": [10, 20.5]}').k[1]", 20.5, "JSON.parse");

  jerry_value_t result = eval("throw new RangeError('out of range')");
  check(jerry_value_is_exception(result), "throw gives an exception");
  result = jerry_exception_value(result, true);
  check(jerry_value_is_object(result) && jerry_error_type(result) == JERRY_ERROR_RANGE,
        "thrown RangeError");
  jerry_value_free(result);

  check(jerryx_register_global("sum", sum), "jerryx_register_global");
  check(jerryx_register_global("assert", jerryx_handler_assert), "register jerryx_handler_assert");
  check_number("sum(1, 2, 3.5) * 2", 13.0, "native function called from script");
  result = eval("assert(sum() === 0 && sum(40, 2) === 42)");
  check(jerry_value_is_true(result), "jerryx_handler_assert");
  jerry_value_free(result);
  result = eval("sum(1, 'x')");
  check(jerry_value_is_exception(result), "native function throws");
  jerry_value_free(result);

#if TEST_JERRYX_ARG
  check(jerryx_register_global("scale", scale), "register scale");
  check_number("scale(2.5, '3.9') + scale(4)", 11.5, "jerryx_arg number and int32 transforms");
  result = eval("scale('4')");
  check(jerry_value_is_exception(result), "jerryx_arg rejects coercion");
  jerry_value_free(result);
  result = eval("scale(1, 3e10)");
  check(jerry_value_is_exception(result), "jerryx_arg range check");
  jerry_value_free(result);
#endif

  double host_seconds = static_cast<double>(std::time(NULL));
  result = eval("Date.now() / 1000");
  check(jerry_value_is_number(result) && jerry_value_as_number(result) > host_seconds - 60 &&
            jerry_value_as_number(result) < host_seconds + 60,
        "Date.now from the port's clock");
  jerry_value_free(result);

  jerry_cleanup();
  if (failures == 0) {
    std::printf("ok\n");
  }
  return failures != 0;
}
