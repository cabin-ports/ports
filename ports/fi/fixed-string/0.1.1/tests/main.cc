#include <fixed_string.hpp>

#include <cstdio>
#include <sstream>
#include <string_view>

using namespace std::string_view_literals;

static int failures;
#define CHECK(c) \
    do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

int main()
{
    constexpr fixstr::fixed_string a = "Hello, ";
    constexpr fixstr::fixed_string b = "World!";
    constexpr auto r = a + b;
    static_assert(r.size() == 13);
    static_assert(r[0] == 'H');
    static_assert(decltype(r)::npos == std::string_view::npos);
    CHECK(std::string_view(r) == "Hello, World!"sv);
    CHECK(r.data()[13] == '\0');

    CHECK(a == fixstr::fixed_string("Hello, "));
    CHECK(a != b);
    CHECK(a < b);
    CHECK(b > a);
    CHECK(a <= a);
    CHECK(b >= a);
    CHECK(r == "Hello, World!"sv);
    CHECK("Hello, World!"sv == r);
    CHECK(r != "Hello"sv);
    CHECK(!(a == b));

    auto m = r;
    auto tail = m.substr<7>();
    static_assert(tail.size() == 6);
    CHECK(std::string_view(tail) == "World!"sv);
    auto mid = m.substr<2, 3>();
    static_assert(mid.size() == 3);
    CHECK(std::string_view(mid) == "llo"sv);

    constexpr auto c1 = a + '!';
    constexpr auto c2 = '>' + b;
    static_assert(c1.size() == 8 && c2.size() == 7);
    CHECK(std::string_view(c1) == "Hello, !"sv);
    CHECK(std::string_view(c2) == ">World!"sv);
    CHECK(std::string_view(a + "abc") == "Hello, abc"sv);
    CHECK(std::string_view("abc" + b) == "abcWorld!"sv);

    constexpr fixstr::fixed_wstring w = L"wide";
    static_assert(w.size() == 4);
    CHECK(std::wstring_view(w) == L"wide");

    std::ostringstream os;
    os << r;
    CHECK(os.str() == "Hello, World!");

    return failures != 0;
}
