#include <neko/system/memoryinfo.hpp>
#include <neko/system/platform.hpp>

#include <cstdio>
#include <string>
#include <string_view>

int main() {
  using namespace neko::system;

  constexpr std::string_view os = getOsName();
#if defined(_WIN32)
  static_assert(os == "windows" && isWindows() && !isMacOS() && !isLinux());
#elif defined(__APPLE__)
  static_assert(os == "osx" && isMacOS() && !isWindows() && !isLinux());
#elif defined(__linux__)
  static_assert(os == "linux" && isLinux() && !isWindows() && !isMacOS());
#endif

  const auto version = getOsVersion();
  if (version.find_first_of("0123456789") == std::string::npos) {
    std::fprintf(stderr, "Unexpected OS version '%s'\n", version.c_str());
    return 1;
  }

  const auto memory = getSystemMemoryInfo();
  if (!memory || memory->totalBytes == 0 || memory->freeBytes > memory->totalBytes) {
    std::fputs("Invalid physical memory statistics\n", stderr);
    return 1;
  }

  constexpr auto mib = 1024ULL * 1024;
  const MemoryInfo sample{4097 * mib, 2 * mib - 1};
  if (sample.toString() != "Total: 4097 MB, Free: 1 MB") {
    std::fputs("Incorrect memory units or rounding\n", stderr);
    return 1;
  }

  std::puts("neko-system: ok");
}
