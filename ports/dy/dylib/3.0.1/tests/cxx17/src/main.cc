// A C++17 consumer: dylib.hpp declares the std::filesystem::path constructor
// there, which the library must define.
#include <dylib.hpp>

#include <cstdio>
#include <filesystem>
#include <string>

int main() {
#if defined(_WIN32)
    const char *expected = "Could not load library './dylib_no_such_lib.dll'";
#elif defined(__APPLE__)
    const char *expected = "Could not load library './libdylib_no_such_lib.dylib'";
#else
    const char *expected = "Could not load library './libdylib_no_such_lib.so'";
#endif
    std::string message;
    try {
        dylib::library lib(std::filesystem::path("./dylib_no_such_lib"),
                           dylib::decorations::os_default());
    } catch (const dylib::load_error &e) {
        message = e.what();
    }
    if (message.find(expected) == std::string::npos) {
        std::fprintf(stderr, "library(std::filesystem::path) gave: %s\n", message.c_str());
        return 1;
    }
    return 0;
}
