/* Includes compat-5.3.h against Lua 5.5 and checks what it adds there:
 * LUA_KFUNCTION defines a continuation that a yielding C function resumes
 * into, and lua_assert compiles to a no-op. */
#include <compat-5.3.h>

#include <stdio.h>

LUA_KFUNCTION(cont) {
  lua_pushinteger(L, (lua_Integer)ctx * 10 + status);
  return 1;
}

static int gen(lua_State *L) {
  lua_pushinteger(L, 7);
  return lua_yieldk(L, 1, 41, cont);
}

int main(void) {
  int failures = 0;
  int n = 0;
  lua_State *L = luaL_newstate();
  lua_State *co;
  if (L == NULL) return 1;
  co = lua_newthread(L);
  lua_pushcfunction(co, gen);

  if (lua_resume(co, L, 0, &n) != LUA_YIELD || n != 1 || lua_tointeger(co, -1) != 7) {
    fprintf(stderr, "first resume did not yield 7\n");
    failures++;
  }
  lua_pop(co, n);
  /* cont ran with ctx 41 and status LUA_YIELD */
  if (lua_resume(co, L, 0, &n) != LUA_OK || n != 1 || lua_tointeger(co, -1) != 410 + LUA_YIELD) {
    fprintf(stderr, "continuation did not return 410 + LUA_YIELD\n");
    failures++;
  }
  lua_assert(0 == 1);
  lua_close(L);
  return failures;
}
