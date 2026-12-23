#include <spdlog/details/os.h>
#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sstream>
#include <string>

#ifdef __ANDROID__
#include <spdlog/sinks/android_sink.h>
#endif

#if (defined(__GLIBC__) || defined(_MSC_VER)) && !defined(SPDLOG_FWRITE_UNLOCKED)
#error "unlocked writes were not detected"
#endif

int main() {
  std::ostringstream out;
  auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(out);
  spdlog::logger logger("test", sink);
#ifdef __ANDROID__
  logger.sinks().push_back(std::make_shared<spdlog::sinks::android_sink_mt>());
#endif
  // An explicit end of line: spdlog's default is "\r\n" on Windows.
  logger.set_formatter(std::unique_ptr<spdlog::formatter>(
      new spdlog::pattern_formatter("[%l] %n: %v", spdlog::pattern_time_type::local, "\n")));
  logger.set_level(spdlog::level::info);

  logger.info("hello {} {}", "cabin", 42);
  logger.debug("filtered out");
  logger.warn("w {:.1f}", 1.25);
  logger.flush();

  if (out.str() != "[info] test: hello cabin 42\n[warning] test: w 1.2\n") return 1;

  logger.set_level(spdlog::level::debug);
  logger.debug("now shown");
  if (out.str().find("[debug] test: now shown\n") == std::string::npos) return 2;

  // MSVC's tmpfile can require write access to the drive root.
  const char* dir = std::getenv("CABIN_PROFILE_DIR");
  if (!dir || !*dir) return 3;
  const std::string path = std::string(dir) + "/port-probe-spdlog.tmp";
  std::FILE* file = std::fopen(path.c_str(), "w+b");
  if (!file) return 4;
  const bool wrote = spdlog::details::os::fwrite_bytes("a\0b", 3, file);
  std::rewind(file);
  const bool matched = std::fgetc(file) == 'a' && std::fgetc(file) == 0 &&
                       std::fgetc(file) == 'b' && std::fgetc(file) == EOF && std::feof(file);
  const int closed = std::fclose(file);
  if (std::remove(path.c_str()) != 0 || closed != 0 || !wrote || !matched) return 5;
  return 0;
}
