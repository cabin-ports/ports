/* genann from C++: shapes, a hand-computed run and train step, activations,
 * write/read round trip and copy. */
#include <math.h>
#include <stdio.h>

#include "genann.h"

static int failures = 0;

static void check(int ok, int line, const char *what) {
  if (!ok) {
    fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(cond) check((cond) != 0, __LINE__, #cond)
#define NEAR(a, b) CHECK(fabs((a) - (b)) < 1e-9)

int main(void) {
  /* Invalid shapes are rejected. */
  CHECK(genann_init(0, 1, 2, 1) == NULL);
  CHECK(genann_init(2, -1, 2, 1) == NULL);
  CHECK(genann_init(2, 1, 0, 1) == NULL);
  CHECK(genann_init(2, 1, 2, 0) == NULL);
  CHECK(genann_init((1 << 20) + 1, 1, 2, 1) == NULL);

  /* Weight and neuron counts. */
  {
    genann *a = genann_init(2, 1, 3, 2);
    genann *b = genann_init(2, 2, 3, 1);
    genann *c = genann_init(3, 0, 0, 2);
    CHECK(a && a->total_weights == 17 && a->total_neurons == 7);
    CHECK(b && b->total_weights == 25 && b->total_neurons == 9);
    CHECK(c && c->total_weights == 8 && c->total_neurons == 5);
    genann_free(a);
    genann_free(b);
    genann_free(c);
  }

  /* Linear 2-input network: -0.5 + 2.0 * 1 + 3.0 * 1, then one train step. */
  {
    genann *a = genann_init(2, 0, 0, 1);
    const double in[2] = {1.0, 1.0};
    const double want[1] = {5.5};
    CHECK(a != NULL);
    if (a) {
      a->activation_output = genann_act_linear;
      a->weight[0] = 0.5;
      a->weight[1] = 2.0;
      a->weight[2] = 3.0;
      NEAR(genann_run(a, in)[0], 4.5);
      genann_train(a, in, want, 0.5);
      NEAR(a->weight[0], 0.0);
      NEAR(a->weight[1], 2.5);
      NEAR(a->weight[2], 3.5);
      NEAR(genann_run(a, in)[0], 6.0);
      genann_free(a);
    }
  }

  /* Backpropagation through a hidden layer. */
  {
    genann *a = genann_init(1, 1, 1, 1);
    const double in[1] = {2.0};
    const double want[1] = {3.0};
    CHECK(a != NULL);
    if (a) {
      a->activation_hidden = genann_act_linear;
      a->activation_output = genann_act_linear;
      a->weight[0] = 0.0;
      a->weight[1] = 1.0;
      a->weight[2] = 0.0;
      a->weight[3] = 1.0;
      NEAR(genann_run(a, in)[0], 2.0);
      genann_train(a, in, want, 0.5);
      NEAR(a->weight[0], -0.5);
      NEAR(a->weight[1], 2.0);
      NEAR(a->weight[2], -0.5);
      NEAR(a->weight[3], 2.0);
      NEAR(genann_run(a, in)[0], 9.5);
      genann_free(a);
    }
  }

  /* Activation functions; the first argument is unused. */
  NEAR(genann_act_sigmoid(NULL, 0.0), 0.5);
  NEAR(genann_act_sigmoid(NULL, 1.0), 0.7310585786300049);
  NEAR(genann_act_sigmoid(NULL, -50.0), 0.0);
  NEAR(genann_act_sigmoid(NULL, 50.0), 1.0);
  NEAR(genann_act_threshold(NULL, 1.0), 1.0);
  NEAR(genann_act_threshold(NULL, 0.0), 0.0);
  NEAR(genann_act_threshold(NULL, -1.0), 0.0);
  NEAR(genann_act_linear(NULL, -3.5), -3.5);
  NEAR(genann_act_tanh(NULL, 1.0), 0.7615941559557649);
  NEAR(genann_act_relu(NULL, -2.0), 0.0);
  NEAR(genann_act_relu(NULL, 2.5), 2.5);

  /* The default activation is the cached sigmoid; all-zero weights give 0.5. */
  {
    genann *a = genann_init(2, 1, 2, 1);
    const double in[2] = {1.0, -1.0};
    int i;
    CHECK(a != NULL);
    if (a) {
      CHECK(a->activation_hidden == genann_act_sigmoid_cached);
      NEAR(genann_act_sigmoid_cached(a, 0.0), 0.5);
      for (i = 0; i < a->total_weights; ++i) a->weight[i] = 0.0;
      NEAR(genann_run(a, in)[0], 0.5);
      genann_free(a);
    }
  }

  /* Write to a temporary file, read back, and copy. */
  {
    genann *a = genann_init(2, 1, 3, 2);
    genann *b = NULL;
    genann *c = NULL;
    FILE *f = tmpfile();
    const double in[2] = {0.25, -0.75};
    int i;
    CHECK(a != NULL);
    CHECK(f != NULL);
    if (a && f) {
      genann_write(a, f);
      rewind(f);
      b = genann_read(f);
      CHECK(b != NULL);
      c = genann_copy(a);
      CHECK(c != NULL);
    }
    if (b && c) {
      CHECK(b->inputs == 2 && b->hidden_layers == 1 && b->hidden == 3 &&
            b->outputs == 2);
      CHECK(b->total_weights == a->total_weights);
      CHECK(c->total_weights == a->total_weights && c->weight != a->weight);
      for (i = 0; i < a->total_weights; ++i) {
        CHECK(b->weight[i] == a->weight[i]);
        CHECK(c->weight[i] == a->weight[i]);
      }
      NEAR(genann_run(b, in)[0], genann_run(a, in)[0]);
      NEAR(genann_run(c, in)[1], genann_run(a, in)[1]);
    }
    genann_free(a);
    genann_free(b);
    genann_free(c);
    if (f) fclose(f);
  }

  /* A stream holding an invalid shape is rejected. */
  {
    FILE *f = tmpfile();
    CHECK(f != NULL);
    if (f) {
      fputs("0 0 0 0", f);
      rewind(f);
      CHECK(genann_read(f) == NULL);
      fclose(f);
    }
  }

  if (failures) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("genann: ok");
  return 0;
}
