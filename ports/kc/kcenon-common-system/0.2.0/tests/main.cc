// The headers patch 0002 completes come first, before common.h brings in the
// logger, Result, event bus and buffer.
#include <kcenon/common/concepts/core.h>
#include <kcenon/common/concepts/logger.h>
#include <kcenon/common/concepts/service.h>
#include <kcenon/common/config/config_watcher.h>
#include <kcenon/common/interfaces/monitoring/metric_collector_interface.h>
#include <kcenon/common/common.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace kc = kcenon::common;
namespace ki = kcenon::common::interfaces;

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, \
                         __LINE__, #cond);                              \
            return 1;                                                   \
        }                                                               \
    } while (0)

namespace {

struct record {
    ki::log_level level;
    std::string message;
};

class capture_logger : public ki::ILogger {
public:
    using ki::ILogger::log;

    kc::VoidResult log(ki::log_level level, const std::string& message) override {
        records.push_back({level, message});
        return kc::VoidResult::ok({});
    }
    kc::VoidResult log(const ki::log_entry& entry) override {
        return log(entry.level, entry.message);
    }
    bool is_enabled(ki::log_level) const override { return true; }
    kc::VoidResult set_level(ki::log_level) override { return kc::VoidResult::ok({}); }
    ki::log_level get_level() const override { return ki::log_level::trace; }
    kc::VoidResult flush() override { return kc::VoidResult::ok({}); }

    std::vector<record> records;
};

static_assert(kc::concepts::Resultable<kc::Result<int>>);
static_assert(kc::concepts::ErrorInfo<kc::error_info>);
static_assert(kc::concepts::LevelAwareLogger<capture_logger>);

}  // namespace

int main() {
    // Result<int>: the ok and error paths, and map / and_then over each.
    kc::Result<int> good = kc::ok(42);
    CHECK(good.is_ok() && !good.is_err());
    CHECK(good.value() == 42);
    CHECK(good.map([](int v) { return v * 2; }).value() == 84);
    auto halve = [](int v) -> kc::Result<int> {
        if (v % 2 != 0) {
            return kc::make_error<int>(kc::error_codes::INVALID_ARGUMENT, "odd", "halve");
        }
        return kc::ok(v / 2);
    };
    CHECK(good.and_then(halve).value() == 21);
    auto odd = good.and_then(halve).and_then(halve);
    CHECK(odd.is_err());
    CHECK(odd.error().code == -1);
    CHECK(odd.error().message == "odd");

    kc::Result<int> bad = kc::make_error<int>(kc::error_codes::NOT_FOUND, "missing", "test");
    CHECK(bad.is_err() && !bad.is_ok());
    CHECK(bad.error().code == -2);
    CHECK(bad.error().message == "missing");
    CHECK(bad.error().module == "test");
    CHECK(bad.value_or(7) == 7);
    auto mapped = bad.map([](int v) { return v + 1; });
    CHECK(mapped.is_err() && mapped.error().code == -2);

    // CircularBuffer: refuses a push when full unless told to overwrite,
    // which drops the oldest element.
    kc::utils::CircularBuffer<int, 3> buffer;
    CHECK(buffer.empty() && buffer.capacity() == 3);
    CHECK(buffer.push(1) && buffer.push(2) && buffer.push(3));
    CHECK(buffer.full());
    CHECK(!buffer.push(4));
    CHECK(buffer.push(5, true));
    CHECK(buffer.size() == 3);
    CHECK(buffer.pop() == 2);
    CHECK(buffer.pop() == 3);
    CHECK(buffer.pop() == 5);
    CHECK(!buffer.pop().has_value());
    CHECK(buffer.empty());

    // Event bus: handlers see only their event type, until unsubscribed.
    auto& bus = kc::get_event_bus();
    double total = 0.0;
    std::vector<int> seen_codes;
    auto metric_id = bus.subscribe<kc::events::metric_event>(
        [&total](const kc::events::metric_event& e) { total += e.value; });
    auto error_id = bus.subscribe<kc::events::error_event>(
        [&seen_codes](const kc::events::error_event& e) { seen_codes.push_back(e.error_code); });
    bus.publish(kc::events::metric_event("latency", 1.5, "ms"));
    bus.publish(kc::events::metric_event("latency", 2.25, "ms"));
    bus.publish(kc::events::error_event("db", "lost", 17));
    CHECK(total == 3.75);
    CHECK(seen_codes == std::vector<int>{17});
    bus.unsubscribe(metric_id);
    bus.publish(kc::events::metric_event("latency", 10.0));
    CHECK(total == 3.75);
    bus.unsubscribe(error_id);

    // LOG_INFO(msg) reaches the default logger, LOG_INFO(name, msg) the
    // named one, on every compiler's preprocessor.
    auto fallback = std::make_shared<capture_logger>();
    auto network = std::make_shared<capture_logger>();
    auto& registry = ki::GlobalLoggerRegistry::instance();
    CHECK(registry.set_default_logger(fallback).is_ok());
    CHECK(registry.register_logger("network", network).is_ok());
    auto started = LOG_INFO("started");
    auto connected = LOG_INFO("network", "connected");
    CHECK(started.is_ok() && connected.is_ok());
    CHECK(fallback->records.size() == 1);
    CHECK(fallback->records[0].level == ki::log_level::info);
    CHECK(fallback->records[0].message == "started");
    CHECK(network->records.size() == 1);
    CHECK(network->records[0].level == ki::log_level::info);
    CHECK(network->records[0].message == "connected");

    std::puts("kcenon-common-system ok");
    return 0;
}
