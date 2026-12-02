#include <atomic>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <set>
#include <string>
#include <vector>

#include <discreture.hpp>

namespace
{
int failures = 0;

#define CHECK(cond)                                                      \
    do                                                                   \
    {                                                                    \
        if (!(cond))                                                     \
        {                                                                \
            std::cerr << __LINE__ << ": check failed: " #cond << "\n";   \
            ++failures;                                                  \
        }                                                                \
    } while (0)

using ints = std::vector<int>;
} // namespace

int main()
{
    // combinations are produced in colex order.
    {
        auto X = discreture::combinations(5, 3);
        CHECK(X.size() == 10);
        std::vector<ints> got;
        for (auto&& c : X)
            got.emplace_back(c.begin(), c.end());
        CHECK(got.size() == 10);
        const std::vector<ints> first = {
          {0, 1, 2}, {0, 1, 3}, {0, 2, 3}, {1, 2, 3}, {0, 1, 4}};
        CHECK(got.size() >= first.size() &&
              std::vector<ints>(got.begin(), got.begin() + first.size()) == first);
        CHECK(got.back() == (ints{2, 3, 4}));
    }

    // partitions of 5, largest part first.
    {
        discreture::partitions P(5);
        CHECK(P.size() == 7);
        std::set<ints> got;
        for (auto&& p : P)
        {
            CHECK(std::accumulate(p.begin(), p.end(), 0) == 5);
            got.insert(ints(p.begin(), p.end()));
        }
        const std::set<ints> want = {{5},       {4, 1},       {3, 2},    {3, 1, 1},
                                     {2, 2, 1}, {2, 1, 1, 1}, {1, 1, 1, 1, 1}};
        CHECK(got == want);
        CHECK(discreture::partitions(5, 2).size() == 2);
    }

    // permutations of {0,1,2,3}: 24 distinct, starting at the identity.
    {
        auto P = discreture::permutations(4);
        CHECK(P.size() == 24);
        std::set<ints> seen;
        for (auto&& p : P)
            seen.insert(ints(p.begin(), p.end()));
        CHECK(seen.size() == 24);
        auto first = P.begin();
        CHECK(*first == (ints{0, 1, 2, 3}));
    }

    // Dyck paths of semilength 3 are the five balanced parenthesizations.
    {
        discreture::dyck_paths D(3);
        CHECK(D.size() == 5);
        std::vector<std::string> got;
        for (auto&& d : D)
            got.push_back(discreture::dyck_paths::to_string(d, "()"));
        const std::vector<std::string> want = {"((()))", "(()())", "()(())", "(())()",
                                               "()()()"};
        CHECK(got == want);
    }

    // Bell(4) = 15 set partitions; Stirling S(4,2) = 7 of them have two parts.
    {
        discreture::set_partitions S(4);
        CHECK(S.size() == 15);
        std::set<std::vector<ints>> seen;
        for (auto&& s : S)
            seen.insert(s);
        CHECK(seen.size() == 15);
        discreture::set_partitions two(4, 2);
        CHECK(two.size() == 7);
        CHECK(*two.begin() == (std::vector<ints>{{0, 1, 2}, {3}}));
    }

    // parallel_for_each splits the range across threads.
    {
        ints v(100);
        std::iota(v.begin(), v.end(), 1);
        std::atomic<int> sum(0);
        discreture::parallel_for_each(v.begin(), v.end(), [&sum](int x) { sum += x; }, 4);
        CHECK(sum == 5050);
    }

    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
