#include <xdf.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

static int failures = 0;

static void check(const char* what, bool ok)
{
    if (!ok)
    {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

static void near(const char* what, double got, double want, double tol)
{
    if (!(std::fabs(got - want) <= tol))
    {
        std::printf("FAIL %s: got %.9f want %.9f\n", what, got, want);
        ++failures;
    }
}

template <typename T> static void put(std::string& s, T v)
{
    // XDF is little-endian; every Cabin target is too.
    s.append(reinterpret_cast<const char*>(&v), sizeof v);
}

// One chunk: a 1-byte length prefix (1) and length, or a 4-byte one (4) once
// the chunk exceeds 255 bytes, then the tag and the payload.
static void chunk(std::string& s, uint16_t tag, const std::string& payload)
{
    size_t len = payload.size() + 2;
    if (len < 256)
    {
        put<uint8_t>(s, 1);
        put<uint8_t>(s, static_cast<uint8_t>(len));
    }
    else
    {
        put<uint8_t>(s, 4);
        put<uint32_t>(s, static_cast<uint32_t>(len));
    }
    put<uint16_t>(s, tag);
    s += payload;
}

// An XDF file with one 100 Hz float32 stream of two channels: channel 0 holds
// 0, 1, 2, ... and channel 1 the constant 3.
static std::string xdf_file(int n)
{
    std::string s = "XDF:";
    chunk(s, 1, "<?xml version=\"1.0\"?><info><version>1.0</version></info>");

    std::string header;
    put<uint32_t>(header, 1);
    header += "<?xml version=\"1.0\"?><info><name>Test</name><type>EEG</type>"
              "<channel_count>2</channel_count><nominal_srate>100</nominal_srate>"
              "<channel_format>float32</channel_format><desc><channels>"
              "<channel><label>Fz</label></channel>"
              "<channel><label>Cz</label></channel>"
              "</channels></desc></info>";
    chunk(s, 2, header);

    std::string samples;
    put<uint32_t>(samples, 1);
    put<uint8_t>(samples, 4);
    put<uint32_t>(samples, static_cast<uint32_t>(n));
    for (int i = 0; i < n; ++i)
    {
        put<uint8_t>(samples, 8);
        put<double>(samples, 10.0 + 0.01 * i);
        put<float>(samples, static_cast<float>(i));
        put<float>(samples, 3.0f);
    }
    chunk(s, 3, samples);

    std::string footer;
    put<uint32_t>(footer, 1);
    footer += "<?xml version=\"1.0\"?><info><first_timestamp>10</first_timestamp>"
              "<last_timestamp>" + std::to_string(10.0 + 0.01 * (n - 1)) +
              "</last_timestamp><sample_count>" + std::to_string(n) +
              "</sample_count></info>";
    chunk(s, 6, footer);
    return s;
}

static void write(const std::filesystem::path& path, const std::string& bytes)
{
    std::ofstream(path, std::ios::binary) << bytes;
}

int main()
{
    const auto path = std::filesystem::temp_directory_path() / "libxdf-cabin-test.xdf";
    const int n = 200;
    write(path, xdf_file(n));

    Xdf x;
    check("load_xdf", x.load_xdf(path.string()) == 0);
    near("version", x.version, 1.0, 0);
    check("one stream", x.streams.size() == 1);
    if (x.streams.size() != 1)
    {
        std::filesystem::remove(path);
        return 1;
    }

    const auto& s = x.streams[0];
    check("name", s.info.name == "Test");
    check("type", s.info.type == "EEG");
    check("channel format", s.info.channel_format == "float32");
    check("channel count", s.info.channel_count == 2);
    near("nominal rate", s.info.nominal_srate, 100.0, 0);
    check("channel labels", s.info.channels.size() == 2 &&
                                s.info.channels[0].at("label") == "Fz" &&
                                s.info.channels[1].at("label") == "Cz");
    near("first timestamp", s.info.first_timestamp, 10.0, 0);
    near("last timestamp", s.info.last_timestamp, 10.0 + 0.01 * (n - 1), 1e-5);
    check("sample count", s.info.sample_count == n);
    near("effective rate", s.info.effective_sample_rate, (n) / (0.01 * (n - 1)), 1e-3);

    const bool shape = s.time_series.size() == 2 && s.time_series[0].size() == n &&
                       s.time_series[1].size() == n && s.time_stamps.size() == n;
    check("series shape", shape);
    if (!shape)
    {
        std::filesystem::remove(path);
        return 1;
    }
    bool values = true;
    for (int i = 0; values && i < n; ++i)
        values = s.time_series[0][i] == static_cast<float>(i) && s.time_series[1][i] == 3.0f;
    check("sample values", values);
    near("timestamp 0", s.time_stamps[0], 10.0, 0);
    near("timestamp 199", s.time_stamps[n - 1], 10.0 + 0.01 * (n - 1), 1e-9);
    check("total channels", x.totalCh == 2);

    // Resampling goes through the smarc C sources: 100 Hz to 200 Hz doubles
    // the length, and the constant channel stays constant away from the edges.
    x.resample(200);
    const auto& r = x.streams[0].time_series;
    const bool resized = r[1].size() >= 2 * n - 4 && r[1].size() <= 2 * n + 4;
    check("resampled length", resized);
    if (resized)
        near("resampled constant", r[1][n], 3.0, 0.05);

    write(path, "ABC:" + xdf_file(1).substr(4));
    Xdf bad;
    check("bad magic", bad.load_xdf(path.string()) == -1);
    check("bad magic loads nothing", bad.streams.empty());

    std::filesystem::remove(path);
    if (failures == 0)
        std::puts("ok");
    return failures == 0 ? 0 : 1;
}
