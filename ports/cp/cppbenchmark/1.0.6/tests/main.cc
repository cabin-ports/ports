#include <benchmark/cppbenchmark.h>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok)
    {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

class CountBenchmark : public CppBenchmark::Benchmark
{
public:
    using Benchmark::Benchmark;

    int calls = 0;
    int last_param = 0;

protected:
    void Run(CppBenchmark::Context& context) override
    {
        ++calls;
        last_param = context.x();
        context.metrics().AddItems(2);
        context.metrics().AddBytes(8);
        auto inner = context.ScopePhase("inner");
    }
};

class LatencyBenchmark : public CppBenchmark::Benchmark
{
public:
    using Benchmark::Benchmark;

protected:
    void Run(CppBenchmark::Context& context) override { context.metrics().AddLatency(10); }
};

struct Seen
{
    std::string name;
    int64_t operations;
    int64_t items;
    int64_t bytes;
    bool latency;
    int64_t min_latency;
    int64_t max_latency;
    double mean_latency;
};

class Collector : public CppBenchmark::Reporter
{
public:
    std::vector<Seen> phases;

    void ReportPhase(const CppBenchmark::PhaseCore& phase, const CppBenchmark::PhaseMetrics& metrics) override
    {
        phases.push_back({phase.name(), metrics.total_operations(), metrics.total_items(), metrics.total_bytes(),
                          metrics.latency(), metrics.min_latency(), metrics.max_latency(), metrics.mean_latency()});
    }
};

} // namespace

int main()
{
    CppBenchmark::Launcher launcher;
    auto count = std::make_shared<CountBenchmark>("count", CppBenchmark::Settings().Attempts(1).Operations(1000).Param(7));
    launcher.AddBenchmark(count);
    launcher.AddBenchmark(
        std::make_shared<LatencyBenchmark>("latency", CppBenchmark::Settings().Operations(100).Latency(1, 1000000, 3, false)));
    launcher.Launch();

    check(count->calls == 1000, "Run called once per operation");
    check(count->last_param == 7, "parameter reaches the context");

    Collector reporter;
    launcher.Report(reporter);
    check(reporter.phases.size() == 3, "root phases and one child");
    if (reporter.phases.size() == 3)
    {
        const Seen& root = reporter.phases[0];
        check(root.name == "count(7)" && root.operations == 1000 && root.items == 2000 && root.bytes == 8000 && !root.latency,
              "count root metrics");
        const Seen& inner = reporter.phases[1];
        check(inner.name == "count(7).inner" && inner.operations == 1000, "child phase metrics");
        const Seen& lat = reporter.phases[2];
        check(lat.name == "latency" && lat.operations == 100 && lat.latency && lat.min_latency == 10 &&
                  lat.max_latency == 10 && lat.mean_latency > 9.9 && lat.mean_latency < 10.1,
              "latency histogram");
    }

    if (failures == 0)
        std::puts("ok");
    return failures == 0 ? 0 : 1;
}
