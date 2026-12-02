// Loads an already-loaded system library through dylib::library and calls
// into it on Linux and Windows; checks the argument, missing-library and
// missing-symbol errors everywhere they apply.  macOS gets no real load: its
// system libraries live only in the dyld shared cache (see cabin.toml).
#include <dylib.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#if defined(__linux__)
#include <dlfcn.h>
#endif

static int failures = 0;

static void check(bool ok, const char *what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

static bool contains(const std::string &text, const char *part) {
    return text.find(part) != std::string::npos;
}

static std::string invalid_argument_message(const char *path) {
    try {
        dylib::library lib(path);
    } catch (const std::invalid_argument &e) {
        return e.what();
    }
    return "(no std::invalid_argument)";
}

static void check_arguments() {
    check(invalid_argument_message(nullptr) == "The library path to lookup is null",
          "a null path throws std::invalid_argument");
    check(invalid_argument_message("") == "The library path to lookup is an empty string",
          "an empty path throws std::invalid_argument");
    check(invalid_argument_message("dylib_no_slash") ==
              "Could not load library 'dylib_no_slash': invalid path",
          "a path without a directory throws std::invalid_argument");
}

static void check_missing_library() {
    dylib::decorations os = dylib::decorations::os_default();
#if defined(_WIN32)
    const char *expected = "./dylib_no_such_lib.dll";
    check(std::string(os.prefix).empty() && std::string(os.suffix) == ".dll",
          "os_default() decorations");
#elif defined(__APPLE__)
    const char *expected = "./libdylib_no_such_lib.dylib";
    check(std::string(os.prefix) == "lib" && std::string(os.suffix) == ".dylib",
          "os_default() decorations");
#else
    const char *expected = "./libdylib_no_such_lib.so";
    check(std::string(os.prefix) == "lib" && std::string(os.suffix) == ".so",
          "os_default() decorations");
#endif

    std::string message;
    try {
        dylib::library lib("./dylib_no_such_lib", os);
    } catch (const dylib::load_error &e) {
        message = e.what();
    }
    check(contains(message, (std::string("Could not load library '") + expected + "'").c_str()),
          "a missing library throws dylib::load_error naming the decorated file");
}

#if defined(_WIN32) || defined(__linux__)
static void check_missing_symbol(const dylib::library &lib) {
    std::string message;
    try {
        lib.get_function<void()>("dylib_no_such_symbol");
    } catch (const dylib::symbol_error &e) {
        message = e.what();
    }
    check(contains(message, "Could not get symbol 'dylib_no_such_symbol'"),
          "a missing symbol throws dylib::symbol_error");
}

static const dylib::symbol_info *find_symbol(const std::vector<dylib::symbol_info> &symbols,
                                             const char *name) {
    for (const auto &symbol : symbols)
        if (symbol.name == name)
            return &symbol;
    return nullptr;
}
#endif

#if defined(_WIN32)
static void check_real_load() {
    char dir[MAX_PATH];
    UINT length = GetSystemDirectoryA(dir, MAX_PATH);
    check(length > 0 && length < MAX_PATH, "GetSystemDirectoryA");
    dylib::library lib(std::string(dir, length) + "\\kernel32.dll");

    auto pid = lib.get_function<decltype(GetCurrentProcessId)>("GetCurrentProcessId");
    check(pid() == GetCurrentProcessId(), "kernel32's GetCurrentProcessId through get_function");

    std::vector<dylib::symbol_info> symbols = lib.symbols();
    const dylib::symbol_info *symbol = find_symbol(symbols, "GetCurrentProcessId");
    check(symbol && symbol->loadable, "symbols() lists GetCurrentProcessId as loadable");

    check_missing_symbol(lib);
}
#elif defined(__linux__)
static void check_real_load() {
    // libm is already loaded: the C++ runtime depends on it.
    Dl_info info;
    void *cos_address = dlsym(RTLD_DEFAULT, "cos");
    if (!cos_address || !dladdr(cos_address, &info) || !info.dli_fname) {
        check(false, "dladdr finds the library that defines cos");
        return;
    }
    dylib::library lib(info.dli_fname);

    check(lib.get_function<double(double)>("cos")(0.0) == 1.0, "libm's cos through get_function");

    // cbrt, as cos is an IFUNC symbol on x86-64, which symbols() does not list.
    std::vector<dylib::symbol_info> symbols = lib.symbols();
    const dylib::symbol_info *symbol = find_symbol(symbols, "cbrt");
    check(symbol && symbol->type == dylib::C && symbol->loadable,
          "symbols() lists cbrt as a loadable C symbol");

    check_missing_symbol(lib);
}
#endif

int main() {
    check_arguments();
    check_missing_library();
#if defined(_WIN32) || defined(__linux__)
    check_real_load();
#endif
    return failures == 0 ? 0 : 1;
}
