/* Runs Lua chunks through the C API and checks their results on the stack:
 * arithmetic, the string, table, utf8 and coroutine libraries, a C
 * function called from Lua, and errors caught by protected calls. */
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

#include <stdio.h>
#include <string.h>

static int failures;

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "lua C test failed: %s\n", what);
    failures++;
  }
}

/* Runs a chunk and leaves its results on an emptied stack. */
static int run(lua_State *L, const char *chunk) {
  lua_settop(L, 0);
  if (luaL_dostring(L, chunk)) {
    const char *msg = lua_tostring(L, -1);
    fprintf(stderr, "lua C test: %s: %s\n", chunk, msg != NULL ? msg : "(error object)");
    failures++;
    return 0;
  }
  return 1;
}

static int is_string(lua_State *L, int idx, const char *expected) {
  size_t len;
  const char *s = lua_tolstring(L, idx, &len);
  return s != NULL && len == strlen(expected) && memcmp(s, expected, len) == 0;
}

/* sum(...) returns the sum of its integer arguments and their count. */
static int sum(lua_State *L) {
  int n = lua_gettop(L);
  lua_Integer total = 0;
  int i;
  for (i = 1; i <= n; i++) total += luaL_checkinteger(L, i);
  lua_pushinteger(L, total);
  lua_pushinteger(L, n);
  return 2;
}

static void arithmetic(lua_State *L) {
  if (run(L, "return 6 * 7, 7 // 2, 7 % -3, 2^10, 7 / 2, 1 / 3, math.maxinteger")) {
    check(lua_isinteger(L, 1) && lua_tointeger(L, 1) == 42, "6 * 7");
    check(lua_isinteger(L, 2) && lua_tointeger(L, 2) == 3, "7 // 2");
    check(lua_tointeger(L, 3) == -2, "7 % -3");
    check(!lua_isinteger(L, 4) && lua_tonumber(L, 4) == 1024.0, "2^10");
    check(lua_tonumber(L, 5) == 3.5, "7 / 2");
    /* Lua 5.5 prints floats with the digits that read back exactly. */
    check(is_string(L, 6, "0.33333333333333331"), "tostring(1 / 3)");
    check(lua_tointeger(L, 7) == LUA_MAXINTEGER, "math.maxinteger");
  }
}

static void strings(lua_State *L) {
  if (run(L, "local s, n = ('hello world'):gsub('o', '0')"
             " return string.format('%5.2f|%d|%q', math.pi, 255, 'a\\n'), s, n,"
             " string.rep('ab', 3, '-'), ('Lua 5.5'):upper(),"
             " string.find('key=value', '(%w+)=(%w+)')")) {
    check(is_string(L, 1, " 3.14|255|\"a\\\n\""), "string.format");
    check(is_string(L, 2, "hell0 w0rld") && lua_tointeger(L, 3) == 2, "gsub");
    check(is_string(L, 4, "ab-ab-ab"), "string.rep");
    check(is_string(L, 5, "LUA 5.5"), "upper");
    check(lua_tointeger(L, 6) == 1 && lua_tointeger(L, 7) == 9 && is_string(L, 8, "key") &&
              is_string(L, 9, "value"),
          "string.find captures");
  }
  if (run(L, "return utf8.char(72, 228, 8364), utf8.len('H\\u{E4}\\u{20AC}')")) {
    check(is_string(L, 1, "H\xC3\xA4\xE2\x82\xAC") && lua_tointeger(L, 2) == 3, "utf8");
  }
}

static void tables(lua_State *L) {
  /* A table built in C and read from Lua. */
  lua_newtable(L);
  lua_pushinteger(L, 42);
  lua_setfield(L, -2, "answer");
  lua_pushstring(L, "cabin");
  lua_rawseti(L, -2, 1);
  lua_setglobal(L, "config");
  if (run(L, "return config.answer + 1, #config, config[1] .. '!'")) {
    check(lua_tointeger(L, 1) == 43 && lua_tointeger(L, 2) == 1 && is_string(L, 3, "cabin!"),
          "table from C");
  }
  /* A table built in Lua and read from C. */
  if (run(L, "local t = {} for i = 1, 10 do t[i] = i * i end"
             " table.sort(t, function(a, b) return a > b end)"
             " table.insert(t, 1, 0) return t, table.concat(t, ',', 1, 4)")) {
    check(lua_istable(L, 1) && lua_rawlen(L, 1) == 11, "table length");
    check(lua_rawgeti(L, 1, 2) == LUA_TNUMBER && lua_tointeger(L, -1) == 100, "sorted t[2]");
    check(lua_rawgeti(L, 1, 11) == LUA_TNUMBER && lua_tointeger(L, -1) == 1, "sorted t[11]");
    check(is_string(L, 2, "0,100,81,64"), "table.concat");
  }
}

static void c_function(lua_State *L) {
  lua_register(L, "sum", sum);
  if (run(L, "return sum(40, 2), select(2, sum(1, 2, 3, 4))")) {
    check(lua_tointeger(L, 1) == 42 && lua_tointeger(L, 2) == 4, "sum from Lua");
  }
  if (run(L, "return pcall(sum, 1, 'x')")) {
    check(lua_toboolean(L, 1) == 0 && lua_isstring(L, 2) &&
              strstr(lua_tostring(L, 2), "bad argument #2") != NULL &&
              strstr(lua_tostring(L, 2), "number expected, got string") != NULL,
          "luaL_checkinteger error");
  }
}

static void coroutines(lua_State *L) {
  if (run(L, "local co = coroutine.wrap(function(a)"
             " local b = coroutine.yield(a + 1) return b * 2 end)"
             " local first = co(1) return first, co(10)")) {
    check(lua_tointeger(L, 1) == 2 && lua_tointeger(L, 2) == 20, "coroutine.wrap");
  }
}

static void errors(lua_State *L) {
  lua_settop(L, 0);
  check(luaL_loadstring(L, "error('boom', 0)") == LUA_OK, "load error chunk");
  check(lua_pcall(L, 0, 0, 0) == LUA_ERRRUN && is_string(L, -1, "boom"), "error('boom', 0)");
  lua_settop(L, 0);
  check(luaL_loadstring(L, "local t = nil return t.x") == LUA_OK, "load index chunk");
  check(lua_pcall(L, 0, 0, 0) == LUA_ERRRUN &&
            strstr(lua_tostring(L, -1), "attempt to index a nil value") != NULL,
        "index nil");
  lua_settop(L, 0);
  check(luaL_loadstring(L, "return +") == LUA_ERRSYNTAX, "syntax error");
  if (run(L, "return pcall(error, {code = 7})")) {
    check(lua_toboolean(L, 1) == 0 && lua_istable(L, 2) &&
              lua_getfield(L, 2, "code") == LUA_TNUMBER &&
              lua_tointeger(L, -1) == 7,
          "pcall with an error object");
  }
}

int main(void) {
  lua_State *L = luaL_newstate();
  if (L == NULL) {
    fprintf(stderr, "lua C test failed: luaL_newstate\n");
    return 1;
  }
  luaL_openlibs(L);
  check(LUA_VERSION_NUM == 505, "LUA_VERSION_NUM");
  arithmetic(L);
  strings(L);
  tables(L);
  c_function(L);
  coroutines(L);
  errors(L);
  lua_close(L);
  return failures == 0 ? 0 : 1;
}
