// libsvm: train a linear C-SVC on four points and check labels, support
// vectors, predictions and parameter validation.
#include <cmath>
#include <cstdio>
#include <cstring>

#include "svm.h"

static int failures = 0;

#define CHECK(cond)                                                        \
  do {                                                                     \
    if (!(cond)) {                                                         \
      std::fprintf(stderr, "main.cc:%d: check failed: %s\n", __LINE__,     \
                   #cond);                                                 \
      ++failures;                                                          \
    }                                                                      \
  } while (0)

static void quiet(const char *) {}

int main() {
  svm_set_print_string_function(quiet);
  CHECK(libsvm_version == 337);

  const double xs[4] = {-2, -1, 1, 2};
  double ys[4] = {-1, -1, 1, 1};
  svm_node rows[4][2];
  svm_node *x[4];
  for (int i = 0; i < 4; ++i) {
    rows[i][0].index = 1;
    rows[i][0].value = xs[i];
    rows[i][1].index = -1;
    rows[i][1].value = 0;
    x[i] = rows[i];
  }
  svm_problem prob = {4, ys, x};

  svm_parameter param = {};
  param.svm_type = C_SVC;
  param.kernel_type = LINEAR;
  param.cache_size = 1;
  param.eps = 1e-3;
  param.C = 1;
  param.shrinking = 1;
  CHECK(svm_check_parameter(&prob, &param) == NULL);

  svm_model *model = svm_train(&prob, &param);
  CHECK(model != NULL);
  CHECK(svm_get_svm_type(model) == C_SVC);
  CHECK(svm_get_nr_class(model) == 2);
  int labels[2] = {0, 0};
  svm_get_labels(model, labels);
  CHECK(labels[0] == 1 && labels[1] == -1);
  CHECK(svm_get_nr_sv(model) == 2);

  svm_node probe[2] = {{1, 3}, {-1, 0}};
  CHECK(svm_predict(model, probe) == 1.0);
  probe[0].value = -3;
  CHECK(svm_predict(model, probe) == -1.0);
  probe[0].value = 0.5;
  double dec = 0;
  svm_predict_values(model, probe, &dec);
  CHECK(std::fabs(dec - 0.5) < 1e-2);

  svm_free_and_destroy_model(&model);
  CHECK(model == NULL);

  param.kernel_type = RBF;
  param.gamma = -1;
  const char *msg = svm_check_parameter(&prob, &param);
  CHECK(msg != NULL && std::strcmp(msg, "gamma < 0") == 0);
  svm_destroy_param(&param);

  return failures == 0 ? 0 : 1;
}
