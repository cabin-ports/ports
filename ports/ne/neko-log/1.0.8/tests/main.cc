#include <neko/log/nlog.hpp>

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Capture : neko::log::IAppender {
  std::vector<std::string> lines;

  void append(const neko::log::LogRecord& record) override {
    lines.push_back(neko::log::DefaultFormatter{}.format(record));
  }
};

int main() {
  neko::log::Logger logger(neko::log::Level::Info);
  logger.setMode(neko::SyncMode::Sync);
  logger.clearAppenders();
  auto capture = std::make_unique<Capture>();
  const auto& lines = capture->lines;
  logger.addAppender(std::move(capture));

  neko::log::setCurrentThreadName("worker");
  logger.debug("filtered");
  if (!lines.empty()) {
    std::fputs("Debug reached the appender at level Info\n", stderr);
    return 1;
  }

  logger.info("value {}", {"src/job.cc", 17, "run"}, 42);
  if (lines.size() != 1 || !lines.front().ends_with("] [Info] [worker] [job.cc:17] value 42")) {
    std::fputs("Expected one formatted Info record\n", stderr);
    return 2;
  }
}
