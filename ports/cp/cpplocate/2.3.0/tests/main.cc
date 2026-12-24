#include <cpplocate/cpplocate.h>

#ifndef CPPLOCATE_STATIC_DEFINE
#error "CPPLOCATE_STATIC_DEFINE does not reach consumers"
#endif

#include <cstdio>
#include <string>
#include <vector>

static int failures;

#define CHECK(c)                                                              \
  do {                                                                        \
    if (!(c)) {                                                               \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                                             \
    }                                                                         \
  } while (0)

static bool is_sep(char c) { return c == '/' || c == '\\'; }

int main() {
#ifdef _WIN32
  CHECK(cpplocate::pathSeparator() == "\\");
  CHECK(cpplocate::libPrefix().empty());
  CHECK(cpplocate::libExtension() == "dll");
  CHECK((cpplocate::libExtensions() == std::vector<std::string>{"dll"}));
#elif defined(__APPLE__)
  CHECK(cpplocate::pathSeparator() == "/");
  CHECK(cpplocate::libPrefix().empty());
  CHECK(cpplocate::libExtension() == "dylib");
  CHECK((cpplocate::libExtensions() == std::vector<std::string>{"dylib", "so"}));
#else
  CHECK(cpplocate::pathSeparator() == "/");
  CHECK(cpplocate::libPrefix() == "lib");
  CHECK(cpplocate::libExtension() == "so");
  CHECK((cpplocate::libExtensions() == std::vector<std::string>{"so"}));
#endif

  const std::string exe = cpplocate::getExecutablePath();
  const std::string mod = cpplocate::getModulePath();
  CHECK(!exe.empty() && !mod.empty());
  if (!exe.empty() && !mod.empty()) {
    CHECK(exe[0] == '/' || (exe.size() > 2 && exe[1] == ':' && is_sep(exe[2])));
    // The module path is the executable's directory.
    CHECK(mod.size() + 1 < exe.size());
    CHECK(exe.compare(0, mod.size(), mod) == 0);
    CHECK(is_sep(exe[mod.size()]));

    CHECK(cpplocate::getBundlePath().empty());
    void *symbol = reinterpret_cast<void *>(&cpplocate::getExecutablePath);
    CHECK(!cpplocate::getLibraryPath(symbol).empty());

    // The executable lies in its own directory, so locating its file name
    // finds that directory, and the result names the file.
    const std::string name = exe.substr(mod.size() + 1);
    const std::string found = cpplocate::locatePath(name, "", symbol);
    CHECK(!found.empty());
    if (std::FILE *f = std::fopen((found + name).c_str(), "rb")) {
      std::fclose(f);
    } else {
      CHECK(false);
    }
    CHECK(cpplocate::locatePath("no-such-file-cpplocate", "", symbol).empty());
  }
  return failures != 0;
}
