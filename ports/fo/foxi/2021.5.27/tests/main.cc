#include <foxi/onnxifi_loader.h>

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#define MISSING L"cabin-no-such-onnxifi-backend.dll"
#define SYSTEM_LIB L"kernel32.dll"
#elif defined(__APPLE__)
#define MISSING "cabin-no-such-onnxifi-backend.dylib"
#define SYSTEM_LIB "/usr/lib/libSystem.B.dylib"
#else
#define MISSING "cabin-no-such-onnxifi-backend.so"
#define SYSTEM_LIB "libc.so.6"
#endif

static int failures;

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__,     \
              __LINE__, #cond);                                  \
      failures++;                                                \
    }                                                            \
  } while (0)

/* A failed load leaves the struct zeroed, whatever it held before. */
static void check_zeroed(const struct onnxifi_library* lib) {
  std::size_t i;
  CHECK(lib->handle == NULL);
  CHECK(lib->flags == 0);
  for (i = 0; i < ONNXIFI_LOADER_FUNCTION_COUNT; i++) {
    CHECK(lib->functions[i] == NULL);
  }
}

static void dirty(struct onnxifi_library* lib) {
  std::memset(lib, 0xAB, sizeof *lib);
}

int main(void) {
  struct onnxifi_library lib;

  CHECK(ONNXIFI_STATUS_SUCCESS == 0);
  CHECK(ONNXIFI_STATUS_FATAL_ERROR == 0x0407);
  CHECK(ONNXIFI_LOADER_FLAG_VERSION_1_0 == 0x01);
  CHECK(sizeof lib.functions / sizeof lib.functions[0] == 15);

  /* Without the version flag nothing is loaded. */
  dirty(&lib);
  CHECK(onnxifi_load(0, NULL, &lib) == 0);
  check_zeroed(&lib);

  dirty(&lib);
  CHECK(onnxifi_load(ONNXIFI_LOADER_FLAG_VERSION_MASK &
                         ~ONNXIFI_LOADER_FLAG_VERSION_1_0,
                     SYSTEM_LIB, &lib) == 0);
  check_zeroed(&lib);

  dirty(&lib);
  CHECK(onnxifi_load(ONNXIFI_LOADER_FLAG_VERSION_1_0, MISSING, &lib) == 0);
  check_zeroed(&lib);

  /* A real library that exports no ONNXIFI function is unloaded again. */
  dirty(&lib);
  CHECK(onnxifi_load(ONNXIFI_LOADER_FLAG_VERSION_1_0, SYSTEM_LIB, &lib) == 0);
  check_zeroed(&lib);

  /* Unloading a zeroed struct does nothing. */
  onnxifi_unload(&lib);
  check_zeroed(&lib);
  onnxifi_unload(NULL);

  CHECK(onnxifi_load(ONNXIFI_LOADER_FLAG_VERSION_1_0, NULL, NULL) == 0);

  if (failures == 0) std::puts("ok");
  return failures != 0;
}
