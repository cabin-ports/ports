#include <libcpuid.h>

#include <cstdio>
#include <cstring>

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      std::fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, \
                   #cond);                                            \
      return 1;                                                       \
    }                                                                 \
  } while (0)

int main() {
  CHECK(std::strcmp(cpuid_lib_version(), "0.8.2") == 0);
  CHECK(std::strcmp(cpu_architecture_str(ARCHITECTURE_X86), "x86") == 0);
  CHECK(std::strcmp(cpu_architecture_str(ARCHITECTURE_ARM), "ARM") == 0);
  CHECK(std::strcmp(cpu_feature_str(CPU_FEATURE_SSE2), "sse2") == 0);
  CHECK(cpuid_get_total_cpus() >= 1);

  // Leaves 0 and 1 of upstream's tests/intel/x86-64/skylake/intel-cc150-cpu.test,
  // with the highest leaf lowered to 1.
  cpu_raw_data_t raw = {};
  raw.basic_cpuid[0][EAX] = 0x00000001;
  raw.basic_cpuid[0][EBX] = 0x756E6547;
  raw.basic_cpuid[0][ECX] = 0x6C65746E;
  raw.basic_cpuid[0][EDX] = 0x49656E69;
  raw.basic_cpuid[1][EAX] = 0x000906ED;
  raw.basic_cpuid[1][EBX] = 0x00100800;
  raw.basic_cpuid[1][ECX] = 0x7FFAFBBF;
  raw.basic_cpuid[1][EDX] = 0xBFEBFBFF;
  cpu_id_t id;
  CHECK(cpu_identify(&raw, &id) == ERR_OK);
  CHECK(id.architecture == ARCHITECTURE_X86);
  CHECK(id.vendor == VENDOR_INTEL);
  CHECK(std::strcmp(id.vendor_str, "GenuineIntel") == 0);
  CHECK(id.x86.family == 6 && id.x86.model == 0xE && id.x86.stepping == 0xD);
  CHECK(id.x86.ext_family == 6 && id.x86.ext_model == 0x9E);
  CHECK(id.flags[CPU_FEATURE_SSE2] == 1);
  CHECK(id.flags[CPU_FEATURE_SSE4_2] == 1);
  CHECK(id.flags[CPU_FEATURE_HYPERVISOR] == 0);

  // MIDR of a Cortex-A72 r0p3 (upstream's tests/arm/armv8a/cortex-a72.test).
  cpu_raw_data_t arm = {};
  arm.arm_midr = 0x410FD083;
  CHECK(cpu_identify(&arm, &id) == ERR_OK);
  CHECK(id.architecture == ARCHITECTURE_ARM);
  CHECK(id.vendor == VENDOR_ARM);
  CHECK(std::strcmp(id.vendor_str, "ARM") == 0);
  CHECK(std::strcmp(id.brand_str, "Cortex-A72") == 0);
  CHECK(id.arm.implementer == 0x41 && id.arm.part_num == 0xD08 &&
        id.arm.revision == 3);

#if defined(__x86_64__) || defined(_M_X64)
  CHECK(cpuid_present() == 1);
  CHECK(cpu_identify(nullptr, &id) == ERR_OK);
  CHECK(id.architecture == ARCHITECTURE_X86);
  CHECK(id.flags[CPU_FEATURE_SSE2] == 1);
#elif defined(__APPLE__) && defined(__aarch64__)
  // No HWCAP_CPUID on macOS: upstream reads no ARM registers there.
  CHECK(cpuid_present() == 0);
  CHECK(cpu_identify(nullptr, &id) == ERR_NO_CPUID);
  CHECK(std::strcmp(cpuid_error(), "CPUID instruction is not supported") == 0);
#endif

  std::puts("libcpuid ok");
  return 0;
}
