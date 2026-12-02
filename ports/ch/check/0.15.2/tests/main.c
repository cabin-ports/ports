/* Runs a suite of a passing, a failing and a looping test without fork and
   checks the counts and each failure's type, test case, line and message;
   off Windows, a second run in fork mode, where a test that exits early and
   one that outlives its timeout count as errors. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200112L
#endif
#include <check.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

static void expect(int ok, int line, const char *what)
{
    if (!ok) {
        fprintf(stderr, "main.c:%d: check failed: %s\n", line, what);
        ++failures;
    }
}

#define EXPECT(cond) expect((cond), __LINE__, #cond)

static int fail_line;

START_TEST(t_pass)
{
    ck_assert_int_eq(2 + 2, 4);
    ck_assert_uint_lt(1u, 2u);
    ck_assert_str_eq("cabin", "cabin");
    ck_assert_double_eq_tol(0.1 + 0.2, 0.3, 1e-9);
    ck_assert_ptr_nonnull(&fail_line);
}
END_TEST

START_TEST(t_fail)
{
    fail_line = __LINE__ + 1;
    ck_assert_int_eq(1, 2);
}
END_TEST

START_TEST(t_loop)
{
    ck_assert_int_lt(_i, 3);
}
END_TEST

#ifndef _WIN32
START_TEST(t_exit)
{
    exit(3);
}
END_TEST

START_TEST(t_hang)
{
    volatile int spin = 1;
    while (spin) {
    }
}
END_TEST
#endif

static void run_nofork(void)
{
    Suite *s = suite_create("demo");
    TCase *tc = tcase_create("core");
    SRunner *sr;
    TestResult **f;

    tcase_add_test(tc, t_pass);
    tcase_add_test(tc, t_fail);
    tcase_add_loop_test(tc, t_loop, 0, 4);
    suite_add_tcase(s, tc);
    sr = srunner_create(s);
    if (getenv("CK_FORK") == NULL) {
#ifdef _WIN32
        EXPECT(srunner_fork_status(sr) == CK_NOFORK);
#else
        EXPECT(srunner_fork_status(sr) == CK_FORK);
#endif
    }
    srunner_set_fork_status(sr, CK_NOFORK);
    srunner_run_all(sr, CK_SILENT);

    EXPECT(srunner_ntests_run(sr) == 6);
    EXPECT(srunner_ntests_failed(sr) == 2);
    f = srunner_failures(sr);
    EXPECT(f != NULL);
    if (f != NULL) {
        EXPECT(tr_rtype(f[0]) == CK_FAILURE);
        EXPECT(tr_ctx(f[0]) == CK_CTX_TEST);
        EXPECT(strcmp(tr_tcname(f[0]), "core") == 0);
        EXPECT(tr_lno(f[0]) == fail_line);
        EXPECT(strstr(tr_lfile(f[0]), "main.c") != NULL);
        EXPECT(strcmp(tr_msg(f[0]), "Assertion '1 == 2' failed: 1 == 1, 2 == 2") == 0);
        EXPECT(tr_rtype(f[1]) == CK_FAILURE);
        EXPECT(strcmp(tr_msg(f[1]), "Assertion '_i < 3' failed: _i == 3, 3 == 3") == 0);
        free(f);
    }
    srunner_free(sr);
}

#ifndef _WIN32
static void run_fork(void)
{
    Suite *s = suite_create("forked");
    TCase *tc = tcase_create("children");
    SRunner *sr;
    TestResult **f;

    tcase_add_test(tc, t_pass);
    tcase_add_test(tc, t_exit);
    tcase_add_test(tc, t_hang);
    tcase_set_timeout(tc, 1);
    suite_add_tcase(s, tc);
    sr = srunner_create(s);
    srunner_set_fork_status(sr, CK_FORK);
    srunner_run_all(sr, CK_SILENT);

    EXPECT(srunner_ntests_run(sr) == 3);
    EXPECT(srunner_ntests_failed(sr) == 2);
    f = srunner_failures(sr);
    EXPECT(f != NULL);
    if (f != NULL) {
        EXPECT(tr_rtype(f[0]) == CK_ERROR);
        EXPECT(strcmp(tr_tcname(f[0]), "children") == 0);
        EXPECT(strcmp(tr_msg(f[0]), "Early exit with return value 3") == 0);
        EXPECT(tr_rtype(f[1]) == CK_ERROR);
        EXPECT(strcmp(tr_msg(f[1]), "Test timeout expired") == 0);
        free(f);
    }
    srunner_free(sr);
}
#endif

int main(void)
{
#ifndef _WIN32
    /* check keeps results in a file under TEMP, else P_tmpdir (/var/tmp on
       macOS), which a sandbox may not let it write. */
    if (getenv("TEMP") == NULL && getenv("TMPDIR") != NULL)
        setenv("TEMP", getenv("TMPDIR"), 1);
#endif
    EXPECT(check_major_version == 0);
    EXPECT(check_minor_version == 15);
    EXPECT(check_micro_version == 2);
    EXPECT(CHECK_MAJOR_VERSION == 0 && CHECK_MINOR_VERSION == 15 && CHECK_MICRO_VERSION == 2);
    /* No CK_SUBUNIT between them in this build. */
    EXPECT(CK_LAST == CK_ENV + 1);

    run_nofork();
#ifndef _WIN32
    run_fork();
#endif

    if (failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("check: all checks passed");
    return 0;
}
