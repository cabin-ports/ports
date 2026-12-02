#include <gul14/gul.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#define CHECK(c)                                                    \
    do {                                                            \
        if (!(c)) {                                                 \
            std::printf("FAILED line %d: %s\n", __LINE__, #c);      \
            return 1;                                               \
        }                                                           \
    } while (0)

int main()
{
    CHECK(gul14::trim("  hi \t\n") == "hi");

    auto parts = gul14::split("a,b,,c", ",");
    CHECK(parts.size() == 4);
    CHECK(parts[0] == "a" && parts[1] == "b" && parts[2].empty() && parts[3] == "c");

    auto ok = gul14::to_number<int>("42");
    CHECK(ok.has_value() && *ok == 42);
    CHECK(!gul14::to_number<int>("4x").has_value());

    CHECK(gul14::cat("x", 1, '-', 2.5) == "x1-2.500000");

    CHECK(std::string(gul14::version_api) == "2.13");
    CHECK(std::string(gul14::version_git) == "unknown");

    auto pool = gul14::make_thread_pool(2);
    auto future = pool->add_task([] { return 7; });
    CHECK(future.get_result() == 7);

    return 0;
}
