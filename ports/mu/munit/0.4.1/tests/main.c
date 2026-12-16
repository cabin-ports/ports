#include <munit.h>

#include <stdio.h>
#include <string.h>

static int setups, teardowns, runs, singles, params_seen;

static void* setup(const MunitParameter params[], void* user_data) {
  (void)params;
  (void)user_data;
  setups++;
  return &runs;
}

static void teardown(void* fixture) {
  munit_assert_ptr_equal(fixture, &runs);
  teardowns++;
}

static MunitResult t_assert(const MunitParameter params[], void* data) {
  (void)params;
  munit_assert_ptr_equal(data, &runs);
  runs++;
  munit_assert_true(runs > 0);
  munit_assert_false(runs < 0);
  munit_assert_int(2 + 2, ==, 4);
  munit_assert_uint(3u, <, 4u);
  munit_assert_size(sizeof(int), >=, 2);
  munit_assert_int64(-5, <, 5);
  munit_assert_double_equal(0.1 + 0.2, 0.3, 9);
  munit_assert_string_equal("cabin", "cabin");
  munit_assert_string_not_equal("cabin", "ports");
  munit_assert_memory_equal(3, "abc", "abc");
  munit_assert_memory_not_equal(3, "abc", "abd");
  munit_assert_null((void*)0);
  munit_assert_not_null(&runs);
  return MUNIT_OK;
}

static MunitResult t_rand(const MunitParameter params[], void* data) {
  munit_uint32_t a, b;
  munit_uint8_t buf[8], buf2[8];
  double d;
  int i, v;
  (void)params;
  (void)data;
  munit_rand_seed(42);
  a = munit_rand_uint32();
  munit_rand_seed(42);
  b = munit_rand_uint32();
  munit_assert_uint32(a, ==, b);
  munit_assert_uint32(a, ==, 3649287077u);
  munit_rand_seed(42);
  munit_rand_memory(8, buf);
  munit_rand_seed(42);
  munit_rand_memory(8, buf2);
  munit_assert_memory_equal(8, buf, buf2);
  for (i = 0; i < 200; i++) {
    v = munit_rand_int_range(10, 20);
    munit_assert_int(v, >=, 10);
    munit_assert_int(v, <=, 20);
    d = munit_rand_double();
    munit_assert_double(d, >=, 0.0);
    munit_assert_double(d, <, 1.0);
  }
  return MUNIT_OK;
}

static MunitResult t_param(const MunitParameter params[], void* data) {
  const char* n = munit_parameters_get(params, "n");
  (void)data;
  munit_assert_not_null(n);
  munit_assert_true(strcmp(n, "1") == 0 || strcmp(n, "2") == 0);
  params_seen += n[0] - '0';
  return MUNIT_OK;
}

static MunitResult t_single(const MunitParameter params[], void* data) {
  (void)params;
  (void)data;
  singles++;
  return MUNIT_OK;
}

static MunitResult t_skip(const MunitParameter params[], void* data) {
  (void)params;
  (void)data;
  return MUNIT_SKIP;
}

static MunitResult t_todo(const MunitParameter params[], void* data) {
  (void)params;
  (void)data;
  munit_assert_int(1, ==, 2);
  return MUNIT_OK;
}

static MunitResult f_int(const MunitParameter p[], void* d) {
  (void)p; (void)d;
  munit_assert_int(1, ==, 2);
  return MUNIT_OK;
}
static MunitResult f_string(const MunitParameter p[], void* d) {
  (void)p; (void)d;
  munit_assert_string_equal("abc", "abd");
  return MUNIT_OK;
}
static MunitResult f_memory(const MunitParameter p[], void* d) {
  (void)p; (void)d;
  munit_assert_memory_equal(3, "abc", "abd");
  return MUNIT_OK;
}
static MunitResult f_double(const MunitParameter p[], void* d) {
  (void)p; (void)d;
  munit_assert_double_equal(0.1, 0.2, 9);
  return MUNIT_OK;
}
static MunitResult f_result(const MunitParameter p[], void* d) {
  (void)p; (void)d;
  return MUNIT_FAIL;
}

static int run(MunitTest* tests, unsigned iterations) {
  MunitSuite suite = { (char*)"/s", NULL, NULL, 1, MUNIT_SUITE_OPTION_NONE };
#if defined(_WIN32)
  /* Windows runs in-process and has no --no-fork option. */
  char* argv[] = { (char*)"munit", (char*)"--seed", (char*)"7", NULL };
  const int argc = 3;
#else
  char* argv[] = { (char*)"munit", (char*)"--no-fork", (char*)"--seed", (char*)"7", NULL };
  const int argc = 4;
#endif
  suite.tests = tests;
  suite.iterations = iterations;
  return munit_suite_main(&suite, NULL, argc, argv);
}

int main(void) {
  char* nvals[] = { (char*)"1", (char*)"2", NULL };
  MunitParameterEnum penum[] = { { (char*)"n", nvals }, { NULL, NULL } };
  MunitTest ok[] = {
    { (char*)"/assert", t_assert, setup, teardown, MUNIT_TEST_OPTION_NONE, NULL },
    { (char*)"/rand", t_rand, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL },
    { (char*)"/param", t_param, NULL, NULL, MUNIT_TEST_OPTION_SINGLE_ITERATION, penum },
    { (char*)"/single", t_single, NULL, NULL, MUNIT_TEST_OPTION_SINGLE_ITERATION, NULL },
    { (char*)"/skip", t_skip, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL },
    { (char*)"/todo", t_todo, NULL, NULL, MUNIT_TEST_OPTION_TODO, NULL },
    { NULL, NULL, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL }
  };
  MunitTestFunc fails[] = { f_int, f_string, f_memory, f_double, f_result };
  size_t i;

  if (run(ok, 3) != 0) {
    fputs("passing suite failed\n", stderr);
    return 1;
  }
  /* setup/teardown and /assert run once per iteration; SINGLE_ITERATION tests once. */
  if (setups != 3 || teardowns != 3 || runs != 3 || singles != 1 || params_seen != 3) {
    fprintf(stderr, "counts: %d %d %d %d %d\n", setups, teardowns, runs, singles, params_seen);
    return 1;
  }
  for (i = 0; i < sizeof fails / sizeof fails[0]; i++) {
    MunitTest one[] = {
      { (char*)"/fail", NULL, NULL, NULL, MUNIT_TEST_OPTION_SINGLE_ITERATION, NULL },
      { NULL, NULL, NULL, NULL, MUNIT_TEST_OPTION_NONE, NULL }
    };
    one[0].test = fails[i];
    if (run(one, 1) == 0) {
      fprintf(stderr, "failing test %u was reported as passing\n", (unsigned)i);
      return 1;
    }
  }
  puts("munit ok");
  return 0;
}
