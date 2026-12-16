/* Runs a suite of a passing, a failing and a looping test without fork and
   checks the counts and each failure's type, test case, line and message;
   off Windows, a second run in fork mode, where a test that exits early and
   one that outlives its timeout count as errors, a third where a sleeping
   test under a 0.1 s timeout times out within 0.9 s, which alarm's whole
   second cannot, and CLOCK_REALTIME still read from the system's
   clock_gettime. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200112L
#endif
#include <check.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <time.h>
#endif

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

START_TEST(t_sleep)
{
    struct timespec rest = {2, 0};
    nanosleep(&rest, NULL);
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

static double seconds(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static int subsecond_timeout_fired(void)
{
    Suite *s = suite_create("subsecond");
    TCase *tc = tcase_create("sleeper");
    SRunner *sr;
    TestResult **r;
    double start, elapsed;
    int fired = 0;

    tcase_add_test(tc, t_sleep);
    tcase_set_timeout(tc, 0.1);
    suite_add_tcase(s, tc);
    sr = srunner_create(s);
    srunner_set_fork_status(sr, CK_FORK);
    start = seconds();
    srunner_run_all(sr, CK_SILENT);
    elapsed = seconds() - start;
    r = srunner_results(sr);
    if (r != NULL) {
        fired = srunner_ntests_run(sr) == 1 && tr_rtype(r[0]) == CK_ERROR
            && strcmp(tr_msg(r[0]), "Test timeout expired") == 0
            && elapsed < 0.9;
        free(r);
    }
    srunner_free(sr);
    return fired;
}

static void run_subsecond_timeout(void)
{
    int tries = 0;

    /* Retried on a slow runner: a child that joins its process group after
       the timer fired escapes the kill (check_run.c:485). */
    while (tries < 5 && !subsecond_timeout_fired())
        ++tries;
    EXPECT(tries < 5);
}

static void check_realtime_clock(void)
{
    struct timespec ts;
    time_t now = time(NULL);

    EXPECT(clock_gettime(CLOCK_REALTIME, &ts) == 0);
    EXPECT(ts.tv_sec >= now - 60 && ts.tv_sec <= now + 60);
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
    run_subsecond_timeout();
    check_realtime_clock();
#endif

    if (failures != 0) {
        fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    puts("check: all checks passed");
    return 0;
}
