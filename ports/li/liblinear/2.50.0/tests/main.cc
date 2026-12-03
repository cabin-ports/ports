// The C++ consumer: the same four-point problem through the C API from C++.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "linear.h"

static int failures;

#define CHECK(cond)                                           \
  do {                                                        \
    if (!(cond)) {                                            \
      std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #cond); \
      failures++;                                             \
    }                                                         \
  } while (0)

static void quiet(const char *) {}

static model *fit(const problem &prob, int solver) {
  parameter param = {};
  param.solver_type = solver;
  param.eps = 0.01;
  param.C = 1;
  param.p = 0.1;
  param.nu = 0.5;
  param.regularize_bias = 1;
  CHECK(check_parameter(&prob, &param) == NULL);
  return train(&prob, &param);
}

int main() {
  feature_node x0[] = {{1, 1}, {2, 1}, {-1, 0}};
  feature_node x1[] = {{1, 2}, {2, 2}, {-1, 0}};
  feature_node x2[] = {{1, -1}, {2, -1}, {-1, 0}};
  feature_node x3[] = {{1, -2}, {2, -2}, {-1, 0}};
  feature_node *x[] = {x0, x1, x2, x3};
  double y[] = {1, 1, -1, -1};
  feature_node pos[] = {{1, 3}, {2, 3}, {-1, 0}};
  feature_node neg[] = {{1, -3}, {2, -3}, {-1, 0}};
  problem prob = {4, 2, y, x, -1};
  parameter bad = {};
  int labels[2];
  double est[2];

  set_print_string_function(quiet);
  CHECK(liblinear_version == 250);

  bad.solver_type = L2R_L2LOSS_SVC_DUAL;
  bad.eps = 0.1;
  bad.C = -1;
  const char *err = check_parameter(&prob, &bad);
  CHECK(err != NULL);
  if (err) CHECK(std::strcmp(err, "C <= 0") == 0);

  model *m = fit(prob, L2R_L2LOSS_SVC_DUAL);
  CHECK(m != NULL);
  if (m) {
    CHECK(get_nr_class(m) == 2);
    CHECK(get_nr_feature(m) == 2);
    CHECK(check_probability_model(m) == 0);
    get_labels(m, labels);
    CHECK(labels[0] + labels[1] == 0 && labels[0] * labels[1] == -1);
    CHECK(predict(m, pos) == 1);
    CHECK(predict(m, neg) == -1);
    CHECK(predict(m, x0) == 1 && predict(m, x3) == -1);
    free_and_destroy_model(&m);
    CHECK(m == NULL);
  }

  m = fit(prob, L2R_LR);
  CHECK(m != NULL);
  if (m) {
    CHECK(check_probability_model(m) == 1);
    CHECK(predict(m, pos) == 1);
    CHECK(predict_probability(m, pos, est) == 1);
    CHECK(std::fabs(est[0] + est[1] - 1) < 1e-12);
    get_labels(m, labels);
    CHECK(est[labels[0] == 1 ? 0 : 1] > 0.5);
    CHECK(predict_probability(m, neg, est) == -1);
    free_and_destroy_model(&m);
  }

  if (failures) return 1;
  std::puts("ok");
  return 0;
}
