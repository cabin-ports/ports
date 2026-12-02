// Drives check.h from C++ without fork: a checked fixture that runs around
// every test, tags that select the test cases srunner_run_tagged runs, a
// failing string assertion's message, and the results srunner_results
// keeps for every test.
#include <check.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

int failures = 0;
int setups = 0;
int teardowns = 0;

void expect(bool ok, int line, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
        ++failures;
    }
}

#define EXPECT(cond) expect((cond), __LINE__, #cond)

void setup(void) { ++setups; }
void teardown(void) { ++teardowns; }

START_TEST(t_fast)
{
    ck_assert_int_ge(_i, 0);
    ck_assert_mem_eq("abc", "abc", 3);
}
END_TEST

START_TEST(t_name)
{
    ck_assert_str_eq("cabin", "check");
}
END_TEST

START_TEST(t_slow)
{
    ck_abort_msg("excluded by its tag");
}
END_TEST

}  // namespace

int main()
{
#ifndef _WIN32
    // check keeps results in a file under TEMP, else P_tmpdir (/var/tmp on
    // macOS), which a sandbox may not let it write.
    if (std::getenv("TEMP") == NULL && std::getenv("TMPDIR") != NULL)
        setenv("TEMP", std::getenv("TMPDIR"), 1);
#endif
    Suite *s = suite_create("cxx");
    TCase *fast = tcase_create("fast");
    TCase *slow = tcase_create("slow");
    tcase_set_tags(fast, "quick unit");
    tcase_set_tags(slow, "slow");
    tcase_add_checked_fixture(fast, setup, teardown);
    tcase_add_loop_test(fast, t_fast, 0, 2);
    tcase_add_test(fast, t_name);
    tcase_add_test(slow, t_slow);
    suite_add_tcase(s, fast);
    suite_add_tcase(s, slow);

    SRunner *sr = srunner_create(s);
    srunner_set_fork_status(sr, CK_NOFORK);
    srunner_run_tagged(sr, NULL, NULL, "unit", NULL, CK_SILENT);

    EXPECT(srunner_ntests_run(sr) == 3);
    EXPECT(srunner_ntests_failed(sr) == 1);
    EXPECT(setups == 3);
    EXPECT(teardowns == 3);
    TestResult **r = srunner_results(sr);
    EXPECT(r != NULL);
    if (r != NULL) {
        EXPECT(tr_rtype(r[0]) == CK_PASS);
        EXPECT(tr_rtype(r[1]) == CK_PASS);
        EXPECT(tr_rtype(r[2]) == CK_FAILURE);
        EXPECT(std::strcmp(tr_tcname(r[2]), "fast") == 0);
        EXPECT(std::strcmp(tr_msg(r[2]),
                           "Assertion '\"cabin\" == \"check\"' failed: "
                           "\"cabin\" == \"cabin\", \"check\" == \"check\"") == 0);
        std::free(r);
    }
    srunner_free(sr);

    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("check: all checks passed");
    return 0;
}
