/* Evaluates JavaScript through the C API and checks the results: numbers
 * and their printing, strings with Unicode case mapping, regular
 * expressions, JSON, Date, Math, a C function called from script, and
 * errors caught by a protected call. */
#include <mujs.h>

#include <stdio.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "mujs test failed: %s\n", what);
    failures++;
  }
}

/* Evaluates an expression and compares its string form with want. */
static void expect(js_State *J, const char *expr, const char *want) {
  char src[512];
  const char *got;
  snprintf(src, sizeof src, "var result = String(%s);", expr);
  if (js_dostring(J, src)) {
    fprintf(stderr, "mujs test failed to run: %s\n", expr);
    failures++;
    return;
  }
  js_getglobal(J, "result");
  got = js_tostring(J, -1);
  if (strcmp(got, want) != 0) {
    fprintf(stderr, "mujs test failed: %s = \"%s\", want \"%s\"\n", expr, got, want);
    failures++;
  }
  js_pop(J, 1);
}

static void add(js_State *J) {
  js_pushnumber(J, js_tonumber(J, 1) + js_tonumber(J, 2));
}

int main(void) {
  js_State *J = js_newstate(NULL, NULL, 0);
  check(J != NULL, "js_newstate");
  if (J == NULL)
    return 1;

  expect(J, "1 + 2 * 3", "7");
  expect(J, "1.5 * 1.5", "2.25");
  expect(J, "1e21", "1e+21");
  expect(J, "(255).toString(16)", "ff");
  expect(J, "parseFloat('3.25e2')", "325");
  expect(J, "Math.pow(2, 10) + Math.sqrt(144) + Math.floor(-1.5)", "1034");
  expect(J, "'abc'.toUpperCase() + 'DEF'.toLowerCase()", "ABCdef");
  expect(J, "'stra\\u00dfe'.toUpperCase()", "STRASSE");
  expect(J, "'a,b,c'.split(',').reverse().join('-')", "c-b-a");
  expect(J, "'2026-12-16'.replace(/(\\d+)-(\\d+)-(\\d+)/, '$3/$2/$1')", "16/12/2026");
  expect(J, "/^(\\w+)@(\\w+)\\.com$/i.exec('Ken@Example.COM')[2]", "Example");
  expect(J, "JSON.stringify({a: [1, 2, {b: null}], c: 'x'})", "{\"a\":[1,2,{\"b\":null}],\"c\":\"x\"}");
  expect(J, "JSON.parse('{\"k\": [10, 20, 30]}').k[1]", "20");
  expect(J, "new Date(Date.UTC(2000, 1, 29, 12, 30)).toISOString()", "2000-02-29T12:30:00.000Z");
  expect(J, "[3, 1, 2].sort().map(function (x) { return x * x; })", "1,4,9");

  js_newcfunction(J, add, "add", 2);
  js_setglobal(J, "add");
  expect(J, "add(40, 2)", "42");

  /* A thrown error reaches the protected call as an Error object. */
  js_ploadstring(J, "[test]", "throw new RangeError('out of range')");
  js_pushundefined(J);
  check(js_pcall(J, 0) != 0, "pcall of a throwing script fails");
  js_getproperty(J, -1, "name");
  check(strcmp(js_tostring(J, -1), "RangeError") == 0, "error name");
  js_pop(J, 1);
  js_getproperty(J, -1, "message");
  check(strcmp(js_tostring(J, -1), "out of range") == 0, "error message");
  js_pop(J, 1);
  check(js_gettop(J) == 1, "only the error object is left");
  js_pop(J, 1);

  js_freestate(J);
  return failures ? 1 : 0;
}
