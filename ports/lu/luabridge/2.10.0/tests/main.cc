// Binds C++ functions, a class with properties and a namespace into Lua,
// and reads the results back through LuaRef.
#include <lua.hpp>

#include <LuaBridge/LuaBridge.h>

#include <cstdio>
#include <string>

namespace {

int failures;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "luabridge test failed: %s\n", what);
    failures++;
  }
}

int add(int a, int b) { return a + b; }

double twice(double x) { return 2 * x; }

struct Counter {
  int value;
  explicit Counter(int v) : value(v) {}
  int bump(int by) {
    value += by;
    return value;
  }
  std::string label() const { return "counter:" + std::to_string(value); }
};

bool run(lua_State* L, const char* chunk) {
  lua_settop(L, 0);
  if (luaL_dostring(L, chunk)) {
    std::fprintf(stderr, "luabridge test: %s: %s\n", chunk, lua_tostring(L, -1));
    failures++;
    return false;
  }
  return true;
}

}  // namespace

int main() {
  check(LUABRIDGE_VERSION == 210, "version macro");
  lua_State* L = luaL_newstate();
  luaL_openlibs(L);

  int shared = 7;
  luabridge::getGlobalNamespace(L)
      .addFunction("add", &add)
      .beginNamespace("ns")
      .addProperty("shared", &shared)
      .addFunction("twice", &twice)
      .endNamespace()
      .beginClass<Counter>("Counter")
      .addConstructor<void (*)(int)>()
      .addProperty("value", &Counter::value)
      .addFunction("bump", &Counter::bump)
      .addFunction("label", &Counter::label)
      .endClass();

  if (run(L, "return add(40, 2)")) {
    check(lua_tointeger(L, -1) == 42, "free function");
  }
  if (run(L, "ns.shared = ns.shared * 3; return ns.twice(1.25)")) {
    check(lua_tonumber(L, -1) == 2.5, "namespace function");
    check(shared == 21, "namespace property written through");
  }
  if (run(L, "c = Counter(5); c:bump(3); c.value = c.value + 1; "
             "return c.value, c:label()")) {
    check(lua_tointeger(L, -2) == 9, "class property and method");
    check(std::string(lua_tostring(L, -1)) == "counter:9", "const method string");
  }

  // Lua values and functions through LuaRef; they release before lua_close.
  {
    run(L, "function mul(a, b) return a * b end; t = { n = 4, s = 'x' }");
    luabridge::LuaRef mul = luabridge::getGlobal(L, "mul");
    check(mul.isFunction(), "LuaRef is a function");
    check(mul(6, 7).cast<int>() == 42, "call a Lua function");
    luabridge::LuaRef t = luabridge::getGlobal(L, "t");
    check(t.isTable(), "LuaRef is a table");
    check(t["n"].cast<int>() == 4, "read a table field");
    check(t["s"].cast<std::string>() == "x", "read a string field");
    t["n"] = 10;
    if (run(L, "return t.n")) {
      check(lua_tointeger(L, -1) == 10, "write a table field");
    }
  }

  lua_close(L);
  if (failures == 0) std::puts("luabridge ok");
  return failures == 0 ? 0 : 1;
}
