#ifdef _WIN32
#include <windows.h>
#endif

#include <perfetto.h>

int main() {
  perfetto::TraceConfig config;
  config.set_duration_ms(250);
  config.add_buffers()->set_size_kb(1024);
  config.add_data_sources()->mutable_config()->set_name("track_event");

  perfetto::TraceConfig parsed;
  if (!parsed.ParseFromString(config.SerializeAsString()))
    return 1;
  if (parsed.duration_ms() != 250)
    return 2;
  if (parsed.buffers_size() != 1 || parsed.buffers()[0].size_kb() != 1024)
    return 3;
  if (parsed.data_sources_size() != 1 ||
      parsed.data_sources()[0].config().name() != "track_event")
    return 4;
  return 0;
}
