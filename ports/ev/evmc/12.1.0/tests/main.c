#include <evmc/evmc.h>
#include <evmc/helpers.h>
#include <evmc/instructions.h>
#include <evmc/loader.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      return 1;                                                         \
    }                                                                   \
  } while (0)

/* A library every CI platform has, with no EVMC create function. */
#if defined(_WIN32)
#define SYSTEM_LIBRARY "kernel32.dll"
#elif defined(__APPLE__)
#define SYSTEM_LIBRARY "/usr/lib/libSystem.B.dylib"
#else
#define SYSTEM_LIBRARY "libc.so.6"
#endif

static int check_instructions(void) {
  const char* const* cancun = evmc_get_instruction_names_table(EVMC_CANCUN);
  const char* const* london = evmc_get_instruction_names_table(EVMC_LONDON);
  const struct evmc_instruction_metrics* metrics;

  CHECK(cancun != NULL && london != NULL);
  CHECK(strcmp(cancun[OP_ADD], "ADD") == 0);
  CHECK(strcmp(cancun[OP_KECCAK256], "KECCAK256") == 0);
  CHECK(strcmp(cancun[OP_PUSH0], "PUSH0") == 0);
  CHECK(strcmp(cancun[OP_SELFDESTRUCT], "SELFDESTRUCT") == 0);
  CHECK(cancun[0x0c] == NULL);
  /* PUSH0 arrived with Shanghai. */
  CHECK(london[OP_PUSH0] == NULL);
  CHECK(strcmp(london[OP_PREVRANDAO], "DIFFICULTY") == 0);

  metrics = evmc_get_instruction_metrics_table(EVMC_CANCUN);
  CHECK(metrics != NULL);
  CHECK(metrics[OP_ADD].gas_cost == 3);
  CHECK(metrics[OP_ADD].stack_height_required == 2);
  CHECK(metrics[OP_ADD].stack_height_change == -1);
  CHECK(metrics[OP_PUSH0].gas_cost == 2);
  CHECK(metrics[OP_PUSH0].stack_height_required == 0);
  CHECK(metrics[OP_PUSH0].stack_height_change == 1);
  CHECK(metrics[OP_SLOAD].gas_cost == 100);
  CHECK(evmc_get_instruction_metrics_table(EVMC_ISTANBUL)[OP_SLOAD].gas_cost == 800);
  CHECK(evmc_get_instruction_metrics_table(EVMC_FRONTIER)[OP_SLOAD].gas_cost == 50);

  CHECK(evmc_get_instruction_metrics_table((enum evmc_revision)99) == NULL);
  CHECK(evmc_get_instruction_names_table((enum evmc_revision)99) == NULL);
  return 0;
}

static int check_loader(void) {
  enum evmc_loader_error_code ec = EVMC_LOADER_UNSPECIFIED_ERROR;
  const char* msg;

  CHECK(evmc_load_and_create("", &ec) == NULL);
  CHECK(ec == EVMC_LOADER_INVALID_ARGUMENT);
  msg = evmc_last_error_msg();
  CHECK(msg != NULL && strcmp(msg, "invalid argument: file name cannot be empty") == 0);
  /* Reading the message clears it. */
  CHECK(evmc_last_error_msg() == NULL);

  ec = EVMC_LOADER_UNSPECIFIED_ERROR;
  CHECK(evmc_load(NULL, &ec) == NULL);
  CHECK(ec == EVMC_LOADER_INVALID_ARGUMENT);
  msg = evmc_last_error_msg();
  CHECK(msg != NULL && strcmp(msg, "invalid argument: file name cannot be null") == 0);

  ec = EVMC_LOADER_UNSPECIFIED_ERROR;
  CHECK(evmc_load_and_create("no-such-evmc-vm.so", &ec) == NULL);
  CHECK(ec == EVMC_LOADER_CANNOT_OPEN);
  msg = evmc_last_error_msg();
  CHECK(msg != NULL && strstr(msg, "no-such-evmc-vm.so") != NULL);

  ec = EVMC_LOADER_UNSPECIFIED_ERROR;
  CHECK(evmc_load_and_create(SYSTEM_LIBRARY, &ec) == NULL);
  CHECK(ec == EVMC_LOADER_SYMBOL_NOT_FOUND);
  msg = evmc_last_error_msg();
  CHECK(msg != NULL &&
        strcmp(msg, "EVMC create function not found in " SYSTEM_LIBRARY) == 0);
  return 0;
}

static int check_helpers(void) {
  static const uint8_t output[] = {0xde, 0xad};
  struct evmc_result result = evmc_make_result(EVMC_REVERT, 21, 4, output, sizeof(output));

  CHECK(result.status_code == EVMC_REVERT);
  CHECK(result.gas_left == 21 && result.gas_refund == 4);
  CHECK(result.output_size == 2 && result.output_data != output);
  CHECK(memcmp(result.output_data, output, sizeof(output)) == 0);
  CHECK(result.release != NULL);
  evmc_release_result(&result);

  CHECK(strcmp(evmc_status_code_to_string(EVMC_OUT_OF_GAS), "out of gas") == 0);
  CHECK(strcmp(evmc_revision_to_string(EVMC_CANCUN), "Cancun") == 0);
  CHECK(EVMC_ABI_VERSION == 12);
  return 0;
}

int main(void) {
  if (check_instructions() != 0 || check_loader() != 0 || check_helpers() != 0)
    return 1;
  puts("ok");
  return 0;
}
