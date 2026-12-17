#include <nonius.h++>

#include <iostream>
#include <sstream>

// Each clock read advances time by exactly one eighth of a second.
struct tick_clock {
    using duration = nonius::chrono::milliseconds;
    using period = duration::period;
    using rep = duration::rep;
    using time_point = nonius::chrono::time_point<tick_clock>;
    static constexpr bool is_steady = true;

    static time_point now() noexcept {
        static time_point t{};
        return t += duration(125);
    }
};

NONIUS_BENCHMARK("one \"tick\"", [] { tick_clock::now(); })

int main() {
    const auto& reporters = nonius::global_reporter_registry();
    if (!reporters.count("standard") || !reporters.count("html") || !reporters.count("junit"))
        return 1;

    nonius::configuration cfg;
    cfg.samples = 2;
    cfg.reporter = "csv";
    std::ostringstream output;
    auto* previous = std::cout.rdbuf(output.rdbuf());
    nonius::go<tick_clock>(cfg);
    std::cout.rdbuf(previous);

    return output.str() == "\"one \"\"tick\"\"\"\n0.125000000000000\n0.125000000000000\n" ? 0 : 2;
}
