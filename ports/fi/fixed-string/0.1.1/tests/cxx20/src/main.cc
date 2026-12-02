#include <fixed_string.hpp>

#include <compare>
#include <cstdio>
#include <string_view>

static int failures;
#define CHECK(c) \
    do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// A class-type non-type template parameter.
template <fixstr::fixed_string Name>
struct tag
{
    static constexpr std::string_view name() { return Name; }
};

int main()
{
    static_assert(tag<"alpha">::name() == "alpha");
    CHECK(tag<"alpha">::name() == "alpha");
    CHECK((tag<"abc">::name().size() == 3));

    constexpr fixstr::fixed_string a = "abc";
    constexpr fixstr::fixed_string b = "abd";
    CHECK((a <=> b) < 0);
    CHECK((b <=> a) > 0);
    CHECK((a <=> a) == 0);
    CHECK(a < b);
    CHECK(a == fixstr::fixed_string("abc"));
    CHECK(a != b);

    constexpr fixstr::fixed_u8string u = u8"utf8";
    static_assert(u.size() == 4);
    CHECK(u[0] == u8'u');

    return failures != 0;
}
