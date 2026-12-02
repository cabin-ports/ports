/* The C test's 2-2-1 network in the double-precision library: one fann_run
   checked against the value computed by hand to double precision, and a
   save and reload that keeps it. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <doublefann.h>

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

int main(void) {
  /* Neurons: inputs 0 and 1, bias 2; hidden 3 and 4, bias 5; output 6. */
  static const unsigned int from[9] = {0, 1, 2, 0, 1, 2, 3, 4, 5};
  static const unsigned int to[9] = {3, 3, 3, 4, 4, 4, 6, 6, 6};
  static const fann_type weight[9] = {1, -1, 0.5, 0.5, 0.5, 0.5, 2, 3, 0.5};
  const char *path = temp_path("fann-probe-double.net");
  fann_type in[2] = {1, -0.5};
  struct fann *ann = fann_create_standard(3, 2, 2, 1);
  struct fann *loaded;
  fann_type out;
  char line[32];
  FILE *file;
  unsigned int i;

  check(sizeof(fann_type) == sizeof(double), "fann_type is double");
  check(ann != NULL, "fann_create_standard");
  if (ann == NULL)
    return 1;
  check(fann_get_total_neurons(ann) == 7, "neurons");
  check(fann_get_total_connections(ann) == 9, "connections");

  fann_set_activation_function_hidden(ann, FANN_SIGMOID_SYMMETRIC);
  fann_set_activation_steepness_hidden(ann, 0.5);
  fann_set_activation_function_output(ann, FANN_LINEAR);
  fann_set_activation_steepness_output(ann, 1);
  for (i = 0; i < 9; i++)
    fann_set_weight(ann, from[i], to[i], weight[i]);

  /* tanh(0.5 * 2) and tanh(0.5 * 0.75) from the hidden layer; float
     arithmetic would miss this by about 1e-7. */
  out = fann_run(ann, in)[0];
  check(fabs(out - (2 * tanh(1.0) + 3 * tanh(0.375) + 0.5)) < 1e-12,
        "fann_run");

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
  check(fann_run(loaded, in)[0] == out, "loaded fann_run");

  fann_destroy(loaded);
  fann_destroy(ann);
  if (failures == 0)
    printf("doublefann: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
