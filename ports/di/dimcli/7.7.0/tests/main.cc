#include <dimcli/cli.h>

#include <cstdio>
#include <string>
#include <vector>

static int failures;

#define CHECK(c)                                                              \
    do {                                                                      \
        if (!(c)) {                                                           \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c);      \
            ++failures;                                                       \
        }                                                                     \
    } while (0)

int main() {
    {
        Dim::CliLocal cli;
        auto & count = cli.opt<int>("c count", 1);
        auto & name = cli.opt<std::string>("name", "Unknown");
        auto & loud = cli.opt<bool>("loud");
        auto & other = cli.opt<int>("other", 7);
        auto & files = cli.optVec<std::string>("[FILE]");
        bool ok = cli.parse(std::vector<std::string>{
            "prog", "-c", "42", "--name", "Ada", "--loud", "a.txt", "b.txt"});
        CHECK(ok);
        CHECK(cli.exitCode() == Dim::kExitOk);
        CHECK(*count == 42);
        CHECK(*name == "Ada");
        CHECK(*loud);
        CHECK(*other == 7);
        CHECK(!other);
        CHECK(files.size() == 2);
        CHECK(files.size() == 2 && (*files)[0] == "a.txt" && (*files)[1] == "b.txt");
    }
    {
        Dim::CliLocal cli;
        auto & count = cli.opt<int>("c count", 1);
        auto & loud = cli.opt<bool>("loud");
        bool ok = cli.parse(std::vector<std::string>{"prog"});
        CHECK(ok);
        CHECK(*count == 1);
        CHECK(!*loud);
    }
    {
        Dim::CliLocal cli;
        cli.opt<int>("c count", 1);
        bool ok = cli.parse(std::vector<std::string>{"prog", "-c", "notanumber"});
        CHECK(!ok);
        CHECK(cli.exitCode() == Dim::kExitUsage);
        CHECK(!cli.errMsg().empty());
    }
    return failures ? 1 : 0;
}
