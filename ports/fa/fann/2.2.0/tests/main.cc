// The C test's 2-2-1 network through the FANN::neural_net and
// FANN::training_data wrapper of fann_cpp.h.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include <floatfann.h>
#include <fann_cpp.h>

static int failures = 0;

static void check(bool ok, const char *what) {
  if (!ok) {
    std::fprintf(stderr, "FAIL: %s\n", what);
    failures++;
  }
}

// name in the temporary directory, since the working directory may not be
// writable.
static std::string temp_path(const char *name) {
  const char *dir = std::getenv("TMPDIR");
  if (dir == NULL)
    dir = std::getenv("TEMP");
  return std::string(dir != NULL ? dir : "/tmp") + "/" + name;
}

int main() {
  const std::string path = temp_path("fann-probe-cpp.net");
  const unsigned int layers[3] = {2, 2, 1};
  // Neurons: inputs 0 and 1, bias 2; hidden 3 and 4, bias 5; output 6.
  const unsigned int from[9] = {0, 1, 2, 0, 1, 2, 3, 4, 5};
  const unsigned int to[9] = {3, 3, 3, 4, 4, 4, 6, 6, 6};
  const fann_type weight[9] = {1, -1, 0.5f, 0.5f, 0.5f, 0.5f, 2, 3, 0.5f};
  fann_type in[2] = {1, -0.5f};

  FANN::neural_net net;
  check(net.create_standard_array(3, layers), "create_standard_array");
  check(net.get_num_layers() == 3, "layers");
  check(net.get_num_input() == 2, "inputs");
  check(net.get_num_output() == 1, "outputs");
  check(net.get_total_neurons() == 7, "neurons");
  check(net.get_total_connections() == 9, "connections");

  // The variadic forms, which patch 0001 corrects.
  FANN::neural_net variadic;
  unsigned int sizes[3] = {0, 0, 0};
  check(variadic.create_standard(3, 2, 2, 1), "create_standard");
  variadic.get_layer_array(sizes);
  check(sizes[0] == 2 && sizes[1] == 2 && sizes[2] == 1, "standard layers");
  check(variadic.create_sparse(1, 3, 4, 3, 2), "create_sparse");
  variadic.get_layer_array(sizes);
  check(sizes[0] == 4 && sizes[1] == 3 && sizes[2] == 2, "sparse layers");
  check(variadic.create_shortcut(3, 5, 4, 3), "create_shortcut");
  variadic.get_layer_array(sizes);
  check(sizes[0] == 5 && sizes[1] == 4 && sizes[2] == 3, "shortcut layers");

  net.set_activation_function_hidden(FANN::SIGMOID_SYMMETRIC);
  net.set_activation_steepness_hidden(0.5f);
  net.set_activation_function_output(FANN::LINEAR);
  net.set_activation_steepness_output(1);
  for (int i = 0; i < 9; i++)
    net.set_weight(from[i], to[i], weight[i]);

  // tanh(0.5 * 2) and tanh(0.5 * 0.75) from the hidden layer.
  const double expected = 2 * std::tanh(1.0) + 3 * std::tanh(0.375) + 0.5;
  const fann_type out = net.run(in)[0];
  check(std::fabs(out - expected) < 1e-5, "run");
  check(net.get_errno() == FANN_E_NO_ERROR, "errno");

  check(net.save(path), "save");
  std::string line;
  {
    std::ifstream file(path.c_str());
    std::getline(file, line);
  }
  check(line == "FANN_FLO_2.1", "saved format");
  FANN::neural_net loaded;
  check(loaded.create_from_file(path), "create_from_file");
  std::remove(path.c_str());
  check(loaded.get_total_connections() == 9, "loaded connections");
  check(loaded.run(in)[0] == out, "loaded run");

  // XOR in -1/1, deterministic from the weights above.
  fann_type inputs[4][2], outputs[4][1];
  fann_type *input_rows[4], *output_rows[4];
  for (int i = 0; i < 4; i++) {
    inputs[i][0] = (i & 1) ? 1 : -1;
    inputs[i][1] = (i & 2) ? 1 : -1;
    outputs[i][0] = (i == 1 || i == 2) ? 1 : -1;
    input_rows[i] = inputs[i];
    output_rows[i] = outputs[i];
  }
  FANN::training_data data;
  data.set_train_data(4, 2, input_rows, 1, output_rows);
  check(data.length_train_data() == 4, "length_train_data");
  loaded.set_activation_function_output(FANN::SIGMOID_SYMMETRIC);
  check(loaded.test_data(data) > 0.25f, "MSE before training");
  loaded.train_on_data(data, 1000, 0, 0.001f);
  check(loaded.test_data(data) < 0.002f, "MSE after training");
  for (int i = 0; i < 4; i++)
    check(loaded.run(inputs[i])[0] * outputs[i][0] > 0.8f, "XOR output");

  if (failures == 0)
    std::printf("fann C++: all checks passed\n");
  return failures == 0 ? 0 : 1;
}
