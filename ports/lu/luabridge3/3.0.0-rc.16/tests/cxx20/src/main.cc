#include <lua.hpp>

#include <LuaBridge/LuaBridge.h>
#include <LuaBridge/Span.h>

#include <span>

static_assert(LUABRIDGE_HAS_CXX20_SPAN);

int main() {
  lua_State* L = luaL_newstate();
  if (!L)
    return 1;
  luaL_openlibs(L);
  luabridge::getGlobalNamespace(L).addFunction("subtract", [](int a, int b) { return a - b; });

  const int values[] = {7, 3};
  const char* script =
      "assert(type(v) == 'table' and #v == 2 and v[1] == 7 and v[2] == 3)\n"
      "assert(subtract(v[1], v[2]) == 4)";
  const bool ok = luabridge::setGlobal(L, std::span<const int>(values), "v") &&
                  luaL_dostring(L, script) == LUA_OK;
  lua_close(L);
  return ok ? 0 : 1;
}
