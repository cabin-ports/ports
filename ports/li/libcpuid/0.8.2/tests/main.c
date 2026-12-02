#include <libcpuid.h>

#include <stdio.h>
#include <string.h>

#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, \
              #cond);                                            \
      return 1;                                                  \
    }                                                            \
  } while (0)

int main(void) {
  struct cpu_raw_data_t raw;
  struct cpu_id_t id;

  CHECK(strcmp(cpuid_lib_version(), "0.8.2") == 0);
  CHECK(strcmp(cpu_architecture_str(ARCHITECTURE_X86), "x86") == 0);
  CHECK(strcmp(cpu_architecture_str(ARCHITECTURE_ARM), "ARM") == 0);
  CHECK(strcmp(cpu_feature_str(CPU_FEATURE_SSE2), "sse2") == 0);
  CHECK(cpuid_get_total_cpus() >= 1);

  /* Leaves 0 and 1 of upstream's tests/intel/x86-64/skylake/intel-cc150-cpu.test,
     with the highest leaf lowered to 1. */
  memset(&raw, 0, sizeof raw);
  raw.basic_cpuid[0][EAX] = 0x00000001;
  raw.basic_cpuid[0][EBX] = 0x756E6547;
  raw.basic_cpuid[0][ECX] = 0x6C65746E;
  raw.basic_cpuid[0][EDX] = 0x49656E69;
  raw.basic_cpuid[1][EAX] = 0x000906ED;
  raw.basic_cpuid[1][EBX] = 0x00100800;
  raw.basic_cpuid[1][ECX] = 0x7FFAFBBF;
  raw.basic_cpuid[1][EDX] = 0xBFEBFBFF;
  CHECK(cpu_identify(&raw, &id) == ERR_OK);
  CHECK(id.architecture == ARCHITECTURE_X86);
  CHECK(id.vendor == VENDOR_INTEL);
  CHECK(strcmp(id.vendor_str, "GenuineIntel") == 0);
  CHECK(id.x86.family == 6 && id.x86.model == 0xE && id.x86.stepping == 0xD);
  CHECK(id.x86.ext_family == 6 && id.x86.ext_model == 0x9E);
  CHECK(id.flags[CPU_FEATURE_SSE2] == 1);
  CHECK(id.flags[CPU_FEATURE_SSE4_2] == 1);
  CHECK(id.flags[CPU_FEATURE_HYPERVISOR] == 0);

  /* MIDR of a Cortex-A72 r0p3 (upstream's tests/arm/armv8a/cortex-a72.test). */
  memset(&raw, 0, sizeof raw);
  raw.arm_midr = 0x410FD083;
  CHECK(cpu_identify(&raw, &id) == ERR_OK);
  CHECK(id.architecture == ARCHITECTURE_ARM);
  CHECK(id.vendor == VENDOR_ARM);
  CHECK(strcmp(id.vendor_str, "ARM") == 0);
  CHECK(strcmp(id.brand_str, "Cortex-A72") == 0);
  CHECK(id.arm.implementer == 0x41 && id.arm.part_num == 0xD08 &&
        id.arm.revision == 3);

#if defined(__x86_64__) || defined(_M_X64)
  CHECK(cpuid_present() == 1);
  CHECK(cpu_identify(NULL, &id) == ERR_OK);
  CHECK(id.architecture == ARCHITECTURE_X86);
  CHECK(id.flags[CPU_FEATURE_SSE2] == 1);
#elif defined(__APPLE__) && defined(__aarch64__)
  /* No HWCAP_CPUID on macOS: upstream reads no ARM registers there. */
  CHECK(cpuid_present() == 0);
  CHECK(cpu_identify(NULL, &id) == ERR_NO_CPUID);
  CHECK(strcmp(cpuid_error(), "CPUID instruction is not supported") == 0);
#endif

  puts("libcpuid ok");
  return 0;
}
