/* Registers luaopen_lfs and runs Lua chunks against a directory the test
 * creates and removes. */
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>

#include <lfs.h>

#include <stdio.h>
#include <string.h>

static int failures;

static int run(lua_State *L, const char *chunk) {
  lua_settop(L, 0);
  if (luaL_dostring(L, chunk)) {
    const char *msg = lua_tostring(L, -1);
    fprintf(stderr, "lfs C test: %s\n", msg != NULL ? msg : "(error object)");
    failures++;
    return 0;
  }
  return 1;
}

int main(void) {
  lua_State *L = luaL_newstate();
  if (L == NULL) return 1;
  luaL_openlibs(L);
  luaL_requiref(L, "lfs", luaopen_lfs, 1);
  lua_pop(L, 1);

  run(L,
      "assert(lfs._VERSION == 'LuaFileSystem 1.9.0', lfs._VERSION)\n"
      "local top = 'lfs-test-dir'\n"
      "assert(lfs.mkdir(top))\n"
      "local ok, err = lfs.mkdir(top)\n"
      "assert(not ok and err ~= nil)\n"
      "local a = lfs.attributes(top)\n"
      "assert(a.mode == 'directory')\n"
      "local path = top .. '/data.txt'\n"
      "local f = assert(io.open(path, 'wb'))\n"
      "f:write('hello lfs')\n"
      "f:close()\n"
      "a = lfs.attributes(path)\n"
      "assert(a.mode == 'file' and a.size == 9, a.size)\n"
      "assert(lfs.attributes(path, 'size') == 9)\n"
      "assert(lfs.symlinkattributes(path, 'mode') == 'file')\n"
      "if package.config:sub(1, 1) == '/' then\n"
      "  assert(lfs.link('data.txt', top .. '/sym', true))\n"
      "  assert(lfs.symlinkattributes(top .. '/sym', 'mode') == 'link')\n"
      "  assert(lfs.attributes(top .. '/sym', 'mode') == 'file')\n"
      "  assert(os.remove(top .. '/sym'))\n"
      "end\n"
      "assert(lfs.touch(path, 1000000000, 1000000000))\n"
      "a = lfs.attributes(path)\n"
      "assert(a.modification == 1000000000 and a.access == 1000000000)\n"
      "local names = {}\n"
      "for n in lfs.dir(top) do names[n] = true end\n"
      "assert(names['.'] and names['..'] and names['data.txt'])\n"
      "local count = 0\n"
      "for _ in pairs(names) do count = count + 1 end\n"
      "assert(count == 3, count)\n"
      "local cwd = assert(lfs.currentdir())\n"
      "assert(lfs.chdir(top))\n"
      "assert(lfs.attributes('data.txt', 'size') == 9)\n"
      "assert(lfs.chdir(cwd))\n"
      "local g = assert(io.open(path, 'rb'))\n"
      "assert(lfs.lock(g, 'r'))\n"
      "assert(lfs.unlock(g))\n"
      "g:close()\n"
      "local lock = assert(lfs.lock_dir(top))\n"
      "lock:free()\n"
      "assert(lfs.attributes(top .. '/missing') == nil)\n"
      "assert(not lfs.rmdir(top))\n"
      "assert(os.remove(path))\n"
      "assert(lfs.rmdir(top))\n"
      "assert(lfs.attributes(top) == nil)\n");

  lua_close(L);
  if (failures == 0) puts("lfs C test passed");
  return failures == 0 ? 0 : 1;
}
