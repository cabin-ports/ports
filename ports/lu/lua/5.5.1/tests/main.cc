// Embeds Lua from C++ through lua.hpp: a state on a counting allocator, a
// userdata type with methods and a finalizer, a C++ callback, and errors
// caught by protected calls.
#include <lua.hpp>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "lua C++ test failed: %s\n", what);
    ++failures;
  }
}

struct Usage {
  size_t bytes;
  size_t blocks;
};

void* counting_alloc(void* ud, void* ptr, size_t osize, size_t nsize) {
  Usage* usage = static_cast<Usage*>(ud);
  // With ptr null, osize encodes the kind of object, not a size.
  size_t old = ptr != NULL ? osize : 0;
  if (nsize == 0) {
    std::free(ptr);
    if (ptr != NULL) {
      usage->bytes -= old;
      --usage->blocks;
    }
    return NULL;
  }
  void* block = std::realloc(ptr, nsize);
  if (block != NULL) {
    usage->bytes = usage->bytes - old + nsize;
    if (ptr == NULL) ++usage->blocks;
  }
  return block;
}

struct Counter {
  lua_Integer value;
};

int finalized = 0;

int counter_new(lua_State* L) {
  lua_Integer start = luaL_optinteger(L, 1, 0);
  Counter* counter = static_cast<Counter*>(lua_newuserdatauv(L, sizeof(Counter), 0));
  counter->value = start;
  luaL_setmetatable(L, "Counter");
  return 1;
}

int counter_add(lua_State* L) {
  Counter* counter = static_cast<Counter*>(luaL_checkudata(L, 1, "Counter"));
  counter->value += luaL_checkinteger(L, 2);
  lua_settop(L, 1);
  return 1;
}

int counter_value(lua_State* L) {
  Counter* counter = static_cast<Counter*>(luaL_checkudata(L, 1, "Counter"));
  lua_pushinteger(L, counter->value);
  return 1;
}

int counter_gc(lua_State*) {
  ++finalized;
  return 0;
}

const luaL_Reg counter_methods[] = {
    {"add", counter_add},
    {"value", counter_value},
    {NULL, NULL},
};

// sorted_join(list, sep) sorts a list of strings in C++ and joins them.
// Lua errors unwind with longjmp, so luaL_error runs only once the C++
// objects are gone.
int sorted_join(lua_State* L) {
  luaL_checktype(L, 1, LUA_TTABLE);
  const char* sep = luaL_checkstring(L, 2);
  lua_Integer bad = 0;
  {
    std::vector<std::string> items;
    lua_Integer n = static_cast<lua_Integer>(lua_rawlen(L, 1));
    for (lua_Integer i = 1; i <= n && bad == 0; ++i) {
      size_t len;
      if (lua_rawgeti(L, 1, i) == LUA_TSTRING) {
        const char* s = lua_tolstring(L, -1, &len);
        items.push_back(std::string(s, len));
      } else {
        bad = i;
      }
      lua_pop(L, 1);
    }
    if (bad == 0) {
      std::sort(items.begin(), items.end());
      std::string joined;
      for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) joined += sep;
        joined += items[i];
      }
      lua_pushlstring(L, joined.data(), joined.size());
    }
  }
  if (bad != 0) return luaL_error(L, "item %d is not a string", static_cast<int>(bad));
  return 1;
}

int check_version(lua_State* L) {
  luaL_checkversion(L);
  return 0;
}

bool is_string(lua_State* L, int idx, const char* expected) {
  size_t len;
  const char* s = lua_tolstring(L, idx, &len);
  return s != NULL && std::string(s, len) == expected;
}

bool run(lua_State* L, const char* chunk) {
  lua_settop(L, 0);
  if (luaL_dostring(L, chunk) != 0) {
    const char* msg = lua_tostring(L, -1);
    std::fprintf(stderr, "lua C++ test: %s: %s\n", chunk, msg != NULL ? msg : "(error object)");
    ++failures;
    return false;
  }
  return true;
}

}  // namespace

int main() {
  Usage usage = {0, 0};
  lua_State* L = lua_newstate(counting_alloc, &usage, luaL_makeseed(NULL));
  if (L == NULL) {
    std::fprintf(stderr, "lua C++ test failed: lua_newstate\n");
    return 1;
  }
  lua_pushcfunction(L, check_version);
  check(lua_pcall(L, 0, 0, 0) == LUA_OK, "luaL_checkversion");
  lua_settop(L, 0);
  luaL_openlibs(L);

  luaL_newmetatable(L, "Counter");
  lua_newtable(L);
  luaL_setfuncs(L, counter_methods, 0);
  lua_setfield(L, -2, "__index");
  lua_pushcfunction(L, counter_gc);
  lua_setfield(L, -2, "__gc");
  lua_pop(L, 1);
  lua_register(L, "Counter", counter_new);
  lua_register(L, "sorted_join", sorted_join);

  if (run(L, "local c = Counter(5):add(10):add(-3)"
             " local ok, err = pcall(c.add, 'nope', 1)"
             " return c:value(), ok, err")) {
    check(lua_tointeger(L, 1) == 12, "Counter value");
    check(lua_toboolean(L, 2) == 0 && lua_isstring(L, 3) &&
              std::strstr(lua_tostring(L, 3), "Counter expected, got string") != NULL,
          "luaL_checkudata error");
  }

  if (run(L, "local ok, err = pcall(sorted_join, {'a', {}}, ',')"
             " return sorted_join({'pear', 'apple', 'fig'}, '+'), ok, err,"
             " string.rep('ab', 3)")) {
    check(is_string(L, 1, "apple+fig+pear"), "sorted_join");
    check(lua_toboolean(L, 2) == 0 && is_string(L, 3, "item 2 is not a string"),
          "sorted_join error");
    check(is_string(L, 4, "ababab"), "string.rep");
  }

  lua_settop(L, 0);
  check(luaL_loadstring(L, "error('stop', 0)") == LUA_OK, "load error chunk");
  check(lua_pcall(L, 0, 0, 0) == LUA_ERRRUN && is_string(L, -1, "stop"), "error('stop', 0)");
  lua_settop(L, 0);

  // The collector's count is the allocator's, in KiB plus a remainder.
  size_t counted = static_cast<size_t>(lua_gc(L, LUA_GCCOUNT)) * 1024 +
                   static_cast<size_t>(lua_gc(L, LUA_GCCOUNTB));
  check(usage.blocks > 0 && counted == usage.bytes, "LUA_GCCOUNT matches the allocator");

  lua_close(L);
  check(finalized == 1, "__gc ran once at lua_close");
  check(usage.bytes == 0 && usage.blocks == 0, "lua_close freed every block");
  return failures == 0 ? 0 : 1;
}
