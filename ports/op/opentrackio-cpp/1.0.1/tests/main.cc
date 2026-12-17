#include <opentrackio-cpp/OpenTrackIOSample.h>
#include <nlohmann/json.hpp>

int main() {
  nlohmann::json input;
  input["static"]["camera"]["captureFrameRate"] = {{"num", 30000}, {"denom", 1001}};

  opentrackio::OpenTrackIOSample parsed;
  if (!parsed.initialise(input) || !parsed.getErrors().empty() ||
      !parsed.camera || !parsed.camera->captureFrameRate)
    return 1;
  const auto& rate = *parsed.camera->captureFrameRate;
  if (rate.numerator != 30000 || rate.denominator != 1001)
    return 2;

  // initialise caches the input, so use a fresh sample to exercise serialization.
  opentrackio::OpenTrackIOSample output;
  output.camera = parsed.camera;
  return output.getJson() == input ? 0 : 3;
}
