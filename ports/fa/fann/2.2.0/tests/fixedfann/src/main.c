/* The fixed-point library runs networks trained in floating point and saved
   with fann_save_to_fixed.  The network below is what this port's float
   library's fann_save_to_fixed wrote for the C test's 2-2-1 network with
   FANN_LINEAR_PIECE_SYMMETRIC hidden neurons, a FANN_LINEAR output and
   steepness 1: weights 1, -1, 0.5 (neuron 3), 0.5, 0.5, 0.5 (neuron 4) and
   2, 3, 0.5 (output), at decimal point 13. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fixedfann.h>

static const char *const network[] = {
    "FANN_FIX_2.0",
    "decimal_point=13",
    "num_layers=3",
    "learning_rate=0.700000",
    "connection_rate=1.000000",
    "network_type=0",
    "learning_momentum=0.000000",
    "training_algorithm=2",
    "train_error_function=1",
    "train_stop_function=0",
    "cascade_output_change_fraction=0.010000",
    "quickprop_decay=-0.000100",
    "quickprop_mu=1.750000",
    "rprop_increase_factor=1.200000",
    "rprop_decrease_factor=0.500000",
    "rprop_delta_min=0.000000",
    "rprop_delta_max=50.000000",
    "rprop_delta_zero=0.100000",
    "cascade_output_stagnation_epochs=12",
    "cascade_candidate_change_fraction=0.010000",
    "cascade_candidate_stagnation_epochs=12",
    "cascade_max_out_epochs=150",
    "cascade_min_out_epochs=50",
    "cascade_max_cand_epochs=150",
    "cascade_min_cand_epochs=50",
    "cascade_num_candidate_groups=2",
    "bit_fail_limit=2867",
    "cascade_candidate_limit=8192000",
    "cascade_weight_multiplier=3277",
    "cascade_activation_functions_count=10",
    "cascade_activation_functions=3 5 7 8 10 11 14 15 16 17 ",
    "cascade_activation_steepnesses_count=4",
    "cascade_activation_steepnesses=2048 4096 6144 8192 ",
    "layer_sizes=3 3 2 ",
    "neurons (num_inputs, activation_function, activation_steepness)=(0, 0, "
    "0) (0, 0, 0) (0, 0, 0) (3, 13, 8192) (3, 13, 8192) (0, 13, 8192) (3, 0, "
    "8192) (0, 0, 8192) ",
    "connections (connected_to_neuron, weight)=(0, 8192) (1, -8192) (2, 4096) "
    "(0, 4096) (1, 4096) (2, 4096) (3, 16384) (4, 24576) (5, 4096) ",
};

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
  const char *path = temp_path("fann-probe-fixed.net");
  /* 1 and -0.5 at decimal point 13. */
  fann_type in[2] = {8192, -4096};
  struct fann *ann;
  FILE *file = fopen(path, "w");
  unsigned int i;

  check(sizeof(fann_type) == sizeof(int), "fann_type is int");
  check(file != NULL, "fopen");
  if (file == NULL)
    return 1;
  for (i = 0; i < sizeof network / sizeof network[0]; i++)
    fprintf(file, "%s\n", network[i]);
  fclose(file);
  ann = fann_create_from_file(path);
  remove(path);
  check(ann != NULL, "fann_create_from_file");
  if (ann == NULL)
    return 1;
  check(fann_get_decimal_point(ann) == 13, "decimal point");
  check(fann_get_multiplier(ann) == 8192, "multiplier");
  check(fann_get_total_connections(ann) == 9, "connections");

  /* Neuron 3 clips 1 + 0.5 + 0.5 to 1, neuron 4 passes 0.5 - 0.25 + 0.5:
     2 * 1 + 3 * 0.75 + 0.5 = 4.75 = 38912 / 8192. */
  check(fann_run(ann, in)[0] == 38912, "fann_run");
  check(fann_get_errno((struct fann_error *)ann) == FANN_E_NO_ERROR, "errno");

  fann_destroy(ann);
  if (failures == 0)
    printf("fixedfann: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
