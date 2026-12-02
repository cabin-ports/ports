/* A 2-2-1 network with explicit weights: its sizes, one fann_run checked
   against the value computed by hand, a save and reload that keeps it, and
   RPROP training on in-memory XOR data from those weights. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fann.h>

static int failures = 0;

/* name in the temporary directory, since the working directory may not be
   writable. */
static const char *temp_path(const char *name) {
  static char path[1024];
  const char *dir = getenv("TMPDIR");
  if (dir == NULL)
    dir = getenv("TEMP");
  if (dir == NULL)
    dir = "/tmp";
  if (strlen(dir) + strlen(name) + 2 > sizeof path)
    return name;
  strcpy(path, dir);
  strcat(path, "/");
  strcat(path, name);
  return path;
}

static void check(int ok, const char *what) {
  if (!ok) {
    fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

/* Neurons: inputs 0 and 1, bias 2; hidden 3 and 4, bias 5; output 6. */
static const unsigned int from[9] = {0, 1, 2, 0, 1, 2, 3, 4, 5};
static const unsigned int to[9] = {3, 3, 3, 4, 4, 4, 6, 6, 6};
static const fann_type weight[9] = {1.0f,  -1.0f, 0.5f, 0.5f, 0.5f,
                                    0.5f, 2.0f,  3.0f, 0.5f};

int main(void) {
  const char *path = temp_path("fann-probe-c.net");
  fann_type in[2] = {1.0f, -0.5f};
  struct fann_connection connections[9];
  struct fann *ann = fann_create_standard(3, 2, 2, 1);
  struct fann *loaded;
  struct fann_train_data *xor_data;
  fann_type out, expected;
  char line[32];
  FILE *file;
  unsigned int i, j;

  check(ann != NULL, "fann_create_standard");
  if (ann == NULL)
    return 1;
  check(fann_get_num_layers(ann) == 3, "layers");
  check(fann_get_num_input(ann) == 2, "inputs");
  check(fann_get_num_output(ann) == 1, "outputs");
  /* 2 + 2 + 1 neurons and the input and hidden layers' biases. */
  check(fann_get_total_neurons(ann) == 7, "neurons");
  check(fann_get_total_connections(ann) == 9, "connections");

  fann_set_activation_function_hidden(ann, FANN_SIGMOID_SYMMETRIC);
  fann_set_activation_steepness_hidden(ann, 0.5f);
  fann_set_activation_function_output(ann, FANN_LINEAR);
  fann_set_activation_steepness_output(ann, 1.0f);
  for (i = 0; i < 9; i++)
    fann_set_weight(ann, from[i], to[i], weight[i]);

  fann_get_connection_array(ann, connections);
  for (i = 0; i < 9; i++) {
    for (j = 0; j < 9; j++)
      if (connections[i].from_neuron == from[j] &&
          connections[i].to_neuron == to[j])
        break;
    check(j < 9 && connections[i].weight == weight[j], "connection weight");
  }

  /* FANN_SIGMOID_SYMMETRIC is tanh(steepness * sum):
     neuron 3: tanh(0.5 * (1 + 0.5 + 0.5)) = tanh(1),
     neuron 4: tanh(0.5 * (0.5 - 0.25 + 0.5)) = tanh(0.375). */
  expected = (fann_type)(2.0 * tanh(1.0) + 3.0 * tanh(0.375) + 0.5);
  out = fann_run(ann, in)[0];
  check(fabs(out - expected) < 1e-5, "fann_run");
  check(fann_get_errno((struct fann_error *)ann) == FANN_E_NO_ERROR, "errno");

  check(fann_save(ann, path) == 0, "fann_save");
  file = fopen(path, "r");
  check(file != NULL && fgets(line, sizeof line, file) != NULL &&
            strcmp(line, "FANN_FLO_2.1\n") == 0,
        "saved format");
  if (file != NULL)
    fclose(file);
  loaded = fann_create_from_file(path);
  remove(path);
  check(loaded != NULL, "fann_create_from_file");
  if (loaded == NULL)
    return 1;
  check(fann_get_total_connections(loaded) == 9, "loaded connections");
  check(fann_get_activation_function(loaded, 1, 0) == FANN_SIGMOID_SYMMETRIC,
        "loaded activation");
  check(fann_run(loaded, in)[0] == out, "loaded fann_run");

  /* XOR in -1/1, deterministic from the weights above. */
  xor_data = fann_create_train(4, 2, 1);
  check(xor_data != NULL, "fann_create_train");
  if (xor_data == NULL)
    return 1;
  for (i = 0; i < 4; i++) {
    xor_data->input[i][0] = (i & 1) ? 1.0f : -1.0f;
    xor_data->input[i][1] = (i & 2) ? 1.0f : -1.0f;
    xor_data->output[i][0] = (i == 1 || i == 2) ? 1.0f : -1.0f;
  }
  fann_set_activation_function_output(loaded, FANN_SIGMOID_SYMMETRIC);
  check(fann_test_data(loaded, xor_data) > 0.25f, "MSE before training");
  fann_train_on_data(loaded, xor_data, 1000, 0, 0.001f);
  check(fann_test_data(loaded, xor_data) < 0.002f, "MSE after training");
  for (i = 0; i < 4; i++) {
    out = fann_run(loaded, xor_data->input[i])[0];
    check(out * xor_data->output[i][0] > 0.8f, "XOR output");
  }

  fann_destroy_train(xor_data);
  fann_destroy(loaded);
  fann_destroy(ann);
  if (failures == 0)
    printf("fann C: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
