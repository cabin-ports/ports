#include <g3log/g3log.hpp>
#include <g3log/logworker.hpp>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

struct Record {
  std::string level;
  std::string message;
};

// Receives LogMessages on the sink's own thread; the records outlive it.
struct Sink {
  explicit Sink(std::vector<Record>* out) : out(out) {}
  void receive(g3::LogMessageMover m) {
    out->push_back({m.get().level(), m.get().message()});
  }
  std::vector<Record>* out;
};

int fail(const char* what, const std::vector<Record>& records) {
  std::fprintf(stderr, "FAIL: %s\n", what);
  for (const Record& r : records) {
    std::fprintf(stderr, "  [%s] %s\n", r.level.c_str(), r.message.c_str());
  }
  return 1;
}

}  // namespace

int main() {
  std::vector<Record> records;
  if (!g3::logLevel(INFO) || DEBUG.text != "DEBUG" || DEBUG.value >= INFO.value) {
    return fail("levels", records);
  }

  {
    auto worker = g3::LogWorker::createLogWorker();
    worker->addSink(std::make_unique<Sink>(&records), &Sink::receive);
    g3::initializeLogging(worker.get());

    LOG(INFO) << "answer " << 42;
    LOGF(WARNING, "%d-%s", 7, "x");
    LOG_IF(INFO, 1 + 1 == 3) << "skipped";
  }  // The worker's destructor delivers every queued message, then stops.

  if (records.size() != 2) {
    return fail("record count", records);
  }
  if (records[0].level != "INFO" || records[0].message != "answer 42") {
    return fail("LOG record", records);
  }
  if (records[1].level != "WARNING" || records[1].message != "7-x") {
    return fail("LOGF record", records);
  }
  std::puts("g3log ok");
  return 0;
}
