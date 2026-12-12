#define VMAWARE_DEBUG 0
#include <cstdio>
#include <stdexcept>
#include <string>

#include "vmaware.hpp"

static int failures = 0;

#define CHECK(cond)                                                    \
  do {                                                                 \
    if (!(cond)) {                                                     \
      std::printf("FAIL line %d: %s\n", __LINE__, #cond);              \
      ++failures;                                                      \
    }                                                                  \
  } while (0)

int main() {
  CHECK(VM::flag_to_string(VM::VMID) == "VMID");
  CHECK(VM::flag_to_string(VM::CPU_BRAND) == "CPU_BRAND");
  CHECK(VM::flag_to_string(VM::HYPERVISOR_BIT) == "HYPERVISOR_BIT");
  CHECK(VM::flag_to_string(VM::TPM) == "TPM");
  CHECK(VM::flag_to_string(VM::HIGH_THRESHOLD) == "HIGH_THRESHOLD");
  CHECK(VM::flag_to_string(VM::DEFAULT) == "DEFAULT");

  CHECK(VM::technique_count == VM::HIGH_THRESHOLD);

  // detect() and percentage() agree on the library's own threshold, and
  // percentage() reaches 100 exactly when the threshold is met.
  const bool vm = VM::detect();
  const unsigned pct = VM::percentage();
  CHECK(pct <= 100);
  CHECK(vm == (pct == 100));
  const bool vm_high = VM::detect(VM::HIGH_THRESHOLD);
  if (vm_high) CHECK(vm);

  // Custom techniques are counted, and a percentage above 100 is refused.
  const auto before = VM::technique_count;
  VM::add_custom(10, []() { return false; });
  CHECK(VM::technique_count == before + 1);
  bool refused = false;
  try {
    VM::add_custom(101, []() { return false; });
  } catch (const std::invalid_argument&) {
    refused = true;
  }
  CHECK(refused);
  CHECK(VM::technique_count == before + 1);

  if (failures == 0) std::printf("ok\n");
  return failures;
}
