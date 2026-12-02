#include <cstdio>

#include <iso8601.h>

static bool ok = true;

static void check(bool cond, const char *what) {
    if (!cond) {
        std::printf("FAIL: %s\n", what);
        ok = false;
    }
}

int main() {
    struct tm tm;
    int tz = 0;

    check(ParseIso8601Datetime("2017-09-11T21:52:13+01:00", &tm, &tz), "datetime parses");
    check(tm.tm_year == 117 && tm.tm_mon == 8 && tm.tm_mday == 11, "datetime date");
    check(tm.tm_hour == 21 && tm.tm_min == 52 && tm.tm_sec == 13, "datetime time");
    check(tm.tm_wday == 1 && tm.tm_yday == 253, "datetime wday and yday");
    check(tz == 60, "timezone minutes");
    TmToUtc(&tm, tz);
    check(tm.tm_hour == 20 && tm.tm_min == 52 && tm.tm_sec == 13 && tm.tm_mday == 11, "UTC time");

    check(ParseIso8601Datetime("2017-09-11T00:30:00-05:30", &tm, &tz) && tz == -330, "negative offset");
    TmToUtc(&tm, tz);
    check(tm.tm_mday == 11 && tm.tm_hour == 6 && tm.tm_min == 0, "negative offset to UTC");

    check(ParseIso8601Date("2009-W51-1", &tm), "week date parses");
    check(tm.tm_year == 109 && tm.tm_mon == 11 && tm.tm_mday == 14, "week date is 2009-12-14");

    check(ParseIso8601Date("2023-02-30", &tm), "permissive accepts 2023-02-30");
    check(tm.tm_year == 123 && tm.tm_mon == 2 && tm.tm_mday == 2, "permissive normalizes to 2023-03-02");
    check(!ParseIso8601DateStrict("2023-02-30", &tm), "strict rejects 2023-02-30");
    check(ParseIso8601DateStrict("2024-02-29", &tm) && tm.tm_mon == 1 && tm.tm_mday == 29, "strict accepts a leap day");

    check(!ParseIso8601Datetime("2009-05-19T14:3924", &tm, &tz), "malformed datetime rejected");
    check(!ParseIso8601Date("200905", &tm), "malformed date rejected");

    if (ok) {
        std::printf("ok\n");
    }
    return ok ? 0 : 1;
}
