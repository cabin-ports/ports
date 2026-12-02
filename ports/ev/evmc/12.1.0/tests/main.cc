#include <evmc/evmc.hpp>
#include <evmc/hex.hpp>
#include <evmc/instructions.h>
#include <evmc/loader.h>
#include <evmc/mocked_host.hpp>
#include <evmc/tooling.hpp>

#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>

using namespace evmc::literals;

namespace {

int failures = 0;

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      ++failures;                                                            \
    }                                                                        \
  } while (0)

// A VM for tooling::run: a creation returns its init code as the new
// contract's code; a call returns its input and charges one gas per byte of
// the recipient's code, which it asks the host for.
evmc_result execute(evmc_vm*, const evmc_host_interface* host, evmc_host_context* context,
                    evmc_revision, const evmc_message* msg, const uint8_t* code,
                    size_t code_size) {
  if (msg->kind == EVMC_CREATE)
    return evmc_make_result(EVMC_SUCCESS, msg->gas, 0, code, code_size);
  const auto size = static_cast<int64_t>(host->get_code_size(context, &msg->recipient));
  return evmc_make_result(EVMC_SUCCESS, msg->gas - size, 0, msg->input_data, msg->input_size);
}

bool destroyed = false;

void destroy(evmc_vm*) { destroyed = true; }

evmc_capabilities_flagset get_capabilities(evmc_vm*) { return EVMC_CAPABILITY_EVM1; }

void check_hex() {
  const uint8_t data[] = {0x01, 0x02, 0xff};
  CHECK(evmc::hex(evmc::bytes_view{data, sizeof(data)}) == "0102ff");
  CHECK(evmc::hex(uint8_t{0xa5}) == "a5");

  const auto decoded = evmc::from_hex("0x0aff");
  CHECK(decoded.has_value() && *decoded == (evmc::bytes{0x0a, 0xff}));
  CHECK(decoded.has_value() && evmc::hex(*decoded) == "0aff");
  CHECK(!evmc::from_hex("0xz").has_value());
  CHECK(!evmc::from_hex("0af").has_value());
  CHECK(evmc::validate_hex("DeadBeef"));
  CHECK(!evmc::validate_hex("dead beef"));
  CHECK(evmc::from_spaced_hex(" 0a\tff\n") == (evmc::bytes{0x0a, 0xff}));

  CHECK(evmc::from_hex<evmc::address>("0x01") == 0x01_address);
  CHECK(!evmc::from_hex<evmc::bytes32>(std::string(66, '1')).has_value());
}

void check_mocked_host() {
  evmc::MockedHost host;
  const auto alice = 0x01_address;
  host.accounts[alice].balance = 0x2a_bytes32;
  host.accounts[0x03_address].set_balance(0x0102);

  CHECK(host.account_exists(alice));
  CHECK(!host.account_exists(0x02_address));
  CHECK(host.get_balance(alice) == 0x2a_bytes32);
  CHECK(host.get_balance(0x02_address) == evmc::bytes32{});
  CHECK(host.get_balance(0x03_address) == 0x0102_bytes32);
  CHECK(host.recorded_account_accesses.size() == 5);
}

void check_tooling() {
  static evmc_vm instance{EVMC_ABI_VERSION, "probe", "1.0", destroy, execute,
                          get_capabilities, nullptr};
  const uint8_t code[] = {0x60, 0x2a, 0x00};
  const uint8_t input[] = {0xca, 0xfe};
  {
    evmc::VM vm{&instance};
    CHECK(vm.is_abi_compatible());
    CHECK(vm.has_capability(EVMC_CAPABILITY_EVM1));

    std::ostringstream call;
    CHECK(evmc::tooling::run(vm, EVMC_CANCUN, 1000, {code, sizeof(code)},
                             {input, sizeof(input)}, false, false, call) == 0);
    CHECK(call.str() ==
          "Executing on Cancun with 1000 gas limit\n\n"
          "Result:   success\nGas used: 0\nOutput:   cafe\n");

    // The created code reaches the call through the run's MockedHost.
    std::ostringstream create;
    CHECK(evmc::tooling::run(vm, EVMC_SHANGHAI, 500, {code, sizeof(code)},
                             {input, sizeof(input)}, true, false, create) == 0);
    CHECK(create.str() ==
          "Creating and executing on Shanghai with 500 gas limit\n\n"
          "Result:   success\nGas used: 3\nOutput:   cafe\n");
  }
  CHECK(destroyed);
}

// The C libraries, called from C++.
void check_c_api() {
  CHECK(std::strcmp(evmc_get_instruction_names_table(EVMC_CANCUN)[OP_ADD], "ADD") == 0);
  CHECK(evmc_get_instruction_metrics_table(EVMC_CANCUN)[OP_PUSH0].gas_cost == 2);

  evmc_loader_error_code ec = EVMC_LOADER_UNSPECIFIED_ERROR;
  CHECK(evmc_load_and_create("", &ec) == nullptr);
  CHECK(ec == EVMC_LOADER_INVALID_ARGUMENT);
  const char* msg = evmc_last_error_msg();
  CHECK(msg != nullptr && std::strcmp(msg, "invalid argument: file name cannot be empty") == 0);
}

}  // namespace

int main() {
  check_hex();
  check_mocked_host();
  check_tooling();
  check_c_api();
  if (failures != 0)
    return 1;
  std::puts("ok");
  return 0;
}
