#include <liblocate/liblocate.h>

#ifndef LIBLOCATE_STATIC_DEFINE
#error "LIBLOCATE_STATIC_DEFINE does not reach consumers"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#define CHECK(c)                                                         \
  do {                                                                   \
    if (!(c)) {                                                          \
      fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #c); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static int is_sep(char c) { return c == '/' || c == '\\'; }

int main(void) {
  char sep = 0;
  pathSeparator(&sep);
#ifdef _WIN32
  CHECK(sep == '\\');
#else
  CHECK(sep == '/');
#endif

  char *ext = NULL;
  unsigned int extLen = 0;
  libExtension(&ext, &extLen);
#if defined(_WIN32)
  CHECK(extLen == 3 && ext && memcmp(ext, "dll", 3) == 0);
#elif defined(__APPLE__)
  CHECK(extLen == 5 && ext && memcmp(ext, "dylib", 5) == 0);
#else
  CHECK(extLen == 2 && ext && memcmp(ext, "so", 2) == 0);
#endif
  free(ext);

  char *prefix = NULL;
  unsigned int prefixLen = 99;
  libPrefix(&prefix, &prefixLen);
#if defined(_WIN32) || defined(__APPLE__)
  CHECK(prefixLen == 0);
#else
  CHECK(prefixLen == 3 && prefix && memcmp(prefix, "lib", 3) == 0);
#endif
  free(prefix);

  char **exts = NULL;
  unsigned int *extLens = NULL;
  unsigned int extCount = 0;
  libExtensions(&exts, &extLens, &extCount);
#if defined(__APPLE__)
  CHECK(extCount == 2 && exts && extLens);
  if (extCount == 2 && exts && extLens) {
    CHECK(extLens[0] == 5 && memcmp(exts[0], "dylib", 5) == 0);
    CHECK(extLens[1] == 2 && memcmp(exts[1], "so", 2) == 0);
  }
#else
  CHECK(extCount == 1 && exts && extLens);
  if (extCount == 1 && exts && extLens) {
#ifdef _WIN32
    CHECK(extLens[0] == 3 && memcmp(exts[0], "dll", 3) == 0);
#else
    CHECK(extLens[0] == 2 && memcmp(exts[0], "so", 2) == 0);
#endif
  }
#endif
  if (exts) {
    for (unsigned int i = 0; i < extCount; ++i) free(exts[i]);
  }
  free(exts);
  free(extLens);

  char *exe = NULL, *mod = NULL;
  unsigned int exeLen = 0, modLen = 0;
  getExecutablePath(&exe, &exeLen);
  getModulePath(&mod, &modLen);
  CHECK(exe && mod && exeLen > 0 && modLen > 0);
  if (exe && mod && exeLen > 0 && modLen > 0) {
    CHECK(strlen(exe) == exeLen && strlen(mod) == modLen);
    CHECK(exe[0] == '/' || (exeLen > 2 && exe[1] == ':' && is_sep(exe[2])));
    // The module path is the executable's directory, so the executable is
    // that directory, a separator and a file name.
    CHECK(modLen + 1 < exeLen);
    CHECK(strncmp(exe, mod, modLen) == 0);
    CHECK(is_sep(exe[modLen]));

    char *bundle = NULL;
    unsigned int bundleLen = 99;
    getBundlePath(&bundle, &bundleLen);
    CHECK(bundleLen == 0);
    free(bundle);

    char *lib = NULL;
    unsigned int libLen = 0;
    getLibraryPath((void *)&getExecutablePath, &lib, &libLen);
    CHECK(lib && libLen > 0);
    free(lib);

    // The executable lies in its own directory, so locating its file name
    // finds that directory, and the result names the file.
    const char *name = exe + modLen + 1;
    char *found = NULL;
    unsigned int foundLen = 0;
    locatePath(&found, &foundLen, name, (unsigned int)strlen(name), "", 0,
               (void *)&getExecutablePath);
    CHECK(found && foundLen > 0);
    if (found && foundLen > 0) {
      char *file = malloc(foundLen + strlen(name) + 1);
      memcpy(file, found, foundLen);
      strcpy(file + foundLen, name);
      FILE *f = fopen(file, "rb");
      CHECK(f != NULL);
      if (f) fclose(f);
      free(file);
    }
    free(found);

    char *none = NULL;
    unsigned int noneLen = 99;
    locatePath(&none, &noneLen, "no-such-file-cpplocate", 22, "", 0,
               (void *)&getExecutablePath);
    CHECK(noneLen == 0);
    free(none);
  }
  free(exe);
  free(mod);

  return failures != 0;
}
