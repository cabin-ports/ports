#include <spdlog/details/os.h>
#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/ostream_sink.h>
#include <spdlog/spdlog.h>

#include <cstdio>
#include <memory>
#include <sstream>
#include <string>

int main() {
  std::ostringstream out;
  auto sink = std::make_shared<spdlog::sinks::ostream_sink_mt>(out);
  spdlog::logger logger("test", sink);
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

  // Exercise the write path shared by the file sinks, including an embedded zero.
  std::unique_ptr<std::FILE, decltype(&std::fclose)> file(std::tmpfile(), &std::fclose);
  if (!file || !spdlog::details::os::fwrite_bytes("a\0b", 3, file.get())) return 3;
  std::rewind(file.get());
  if (std::fgetc(file.get()) != 'a' || std::fgetc(file.get()) != 0 ||
      std::fgetc(file.get()) != 'b' || std::fgetc(file.get()) != EOF) return 4;
  return 0;
}
