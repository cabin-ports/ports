#include <lua.hpp>

#include <LuaBridge/LuaBridge.h>
#include <LuaBridge/Vector.h>

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "luabridge3 test failed: %s\n", what);
    ++failures;
  }
}

struct Point {
  int x;
  int y;
  Point(int x_, int y_) : x(x_), y(y_) {}
  int sum() const { return x + y; }
  void scale(int k) {
    x *= k;
    y *= k;
  }
};

int run(lua_State* L, const char* chunk) {
  int rc = luaL_dostring(L, chunk);
  if (rc != LUA_OK) {
    const char* message = lua_tostring(L, -1);
    std::fprintf(stderr, "luabridge3 test: %s: %s\n", chunk,
                 message ? message : "non-string Lua error");
    ++failures;
  }
  return rc;
}

}  // namespace

int main() {
  lua_State* L = luaL_newstate();
  if (!L)
    return 1;
  luaL_openlibs(L);

  int counter = 0;
  luabridge::getGlobalNamespace(L)
      .beginNamespace("t")
      .addFunction("add", [](int a, int b) { return a + b; })
      .addFunction("cat", [](const std::string& a, const std::string& b) { return a + b; })
      .addProperty(
          "counter", [&counter]() { return counter; }, [&counter](int v) { counter = v; })
      .endNamespace()
      .beginClass<Point>("Point")
      .addConstructor<void (*)(int, int)>()
      .addFunction("sum", &Point::sum)
      .addFunction("scale", &Point::scale)
      .addProperty("x", &Point::x)
      .endClass();

  if (run(L, "r = t.add(2, 40); s = t.cat('lua', 'bridge'); t.counter = 9") == LUA_OK) {
    auto r = luabridge::getGlobal(L, "r").cast<int>();
    auto s = luabridge::getGlobal(L, "s").cast<std::string>();
    check(r && *r == 42, "namespace function");
    check(s && *s == "luabridge", "string args");
    check(counter == 9, "property setter");
  }
  counter = 17;
  run(L, "assert(t.counter == 17)");

  if (run(L, "p = Point(3, 4); p:scale(2); v = p:sum() * 3; px = p.x") == LUA_OK) {
    auto v = luabridge::getGlobal(L, "v").cast<int>();
    auto px = luabridge::getGlobal(L, "px").cast<int>();
    auto p = luabridge::getGlobal(L, "p").cast<Point*>();
    check(v && *v == 42, "class methods");
    check(px && *px == 6, "member property");
    check(p && *p && (*p)->x == 6 && (*p)->y == 8, "userdata is the C++ object");
  }

  run(L, "function swap(v) return {v[2], v[1]} end");
  auto swapped = luabridge::getGlobal(L, "swap").call<std::vector<int>>(std::vector<int>{3, 7});
  check(swapped && *swapped == std::vector<int>{7, 3}, "vector round trip");

  run(L, "function twice(n) return n * 2 end");
  auto twice = luabridge::getGlobal(L, "twice").call<int>(21);
  check(twice && *twice == 42, "call a Lua function");

  auto bad = luabridge::getGlobal(L, "twice").call<int>("x");
  check(!bad && bad.error() == luabridge::ErrorCode::LuaFunctionCallFailed,
        "a Lua call error is returned");

  {
    // LuaRefs must be released before lua_close.
    luabridge::LuaRef t = luabridge::getGlobal(L, "t");
    luabridge::LuaRef add = t["add"];
    check(add.isFunction(), "namespace member is a function");
    auto sum = add.call<int>(5, 6);
    check(sum && *sum == 11, "call a registered C++ function from C++");
  }

  lua_close(L);
  return failures == 0 ? 0 : 1;
}
