#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>

#include <memory>
#include <sstream>
#include <string>

#ifdef __ANDROID__
#include <spdlog/details/os.h>
#include <spdlog/sinks/android_sink.h>

#include <cstdio>
#include <cstring>
#endif

int main() {
  std::ostringstream out;
  auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(out);
  spdlog::logger logger("test", sink);
#ifdef __ANDROID__
  logger.sinks().push_back(std::make_shared<spdlog::sinks::android_sink_mt>());
#if defined(__BIONIC__) && defined(__ANDROID_API__) && __ANDROID_API__ >= 23
  char bytes[4] = {};
  std::FILE* file = fmemopen(bytes, sizeof(bytes), "w");
  if (!file) return 3;
  const bool wrote = spdlog::details::os::fwrite_bytes("a\0b", 3, file);
  if (std::fclose(file) != 0 || !wrote || std::memcmp(bytes, "a\0b", 3) != 0) return 4;
#endif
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
  return 0;
}
