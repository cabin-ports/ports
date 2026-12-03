// The json-serialization feature: configuration and status types round-trip
// through nlohmann::json under upstream's key names.
#include <MultiSense/MultiSenseSerialization.hh>

#include <chrono>
#include <cstdio>
#include <string>

static int failures = 0;
#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

int main() {
  using nlohmann::json;
  using multisense::MultiSenseConfig;
  using multisense::MultiSenseStatus;

  CHECK(json(multisense::Status::INTERNAL_ERROR) == "INTERNAL_ERROR");
  CHECK(json("TIMEOUT").get<multisense::Status>() == multisense::Status::TIMEOUT);
  CHECK(json(multisense::DataSource::LEFT_DISPARITY_RAW) == "LEFT_DISPARITY_RAW");

  MultiSenseConfig config;
  config.width = 960;
  config.height = 600;
  config.disparities = MultiSenseConfig::MaxDisparities::D128;
  config.image_config.manual_exposure = MultiSenseConfig::ManualExposureConfig{};
  config.image_config.manual_exposure->exposure_time = std::chrono::microseconds{2500};
  config.time_config = MultiSenseConfig::TimeConfig{};
  config.time_config->ptp_enabled = true;

  const json j = config;
  CHECK(j["width"] == 960);
  CHECK(j["height"] == 600);
  CHECK(j["disparities"] == "D128");
  CHECK(j["frames_per_second"] == 10.0f);
  CHECK(j["image_config"]["manual_exposure"]["exposure_time"] == 2500);
  CHECK(j["time_config"]["ptp_enabled"] == true);
  CHECK(j["aux_config"].is_null());
  CHECK(j.get<MultiSenseConfig>() == config);

  MultiSenseStatus status;
  status.system_ok = true;
  status.camera.cameras_ok = true;
  status.client_network.dropped_messages = 7;
  status.time = MultiSenseStatus::TimeStatus{};
  status.time->network_delay = std::chrono::nanoseconds{50};

  const json s = status;
  CHECK(s["system_ok"] == true);
  CHECK(s["client_network"]["dropped_messages"] == 7);
  CHECK(s["time"]["network_delay"] == 50);
  CHECK(s["ptp"].is_null());

  const auto back = s.get<MultiSenseStatus>();
  CHECK(back.system_ok && back.camera.cameras_ok && !back.camera.processing_pipeline_ok);
  CHECK(back.client_network.dropped_messages == 7);
  CHECK(back.time.has_value() && back.time->network_delay.count() == 50);
  CHECK(!back.ptp.has_value() && !back.power.has_value());

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("libmultisense json: all checks passed");
  return 0;
}
