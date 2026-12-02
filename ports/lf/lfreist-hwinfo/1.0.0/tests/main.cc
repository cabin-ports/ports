#include <hwinfo/hwinfo.h>
#include <hwinfo/utils/PCIMapper.h>
#include <hwinfo/utils/unit.h>

#include <cstdio>
#include <vector>

#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #cond); \
      return 1;                                                              \
    }                                                                        \
  } while (0)

int main() {
  // What holds on every CI runner, whatever its hardware.
  hwinfo::OS os;
  CHECK(!os.name().empty());
  CHECK(os.isLittleEndian() && !os.isBigEndian());
  CHECK(os.is64bit() != os.is32bit());

  const std::vector<hwinfo::CPU> cpus = hwinfo::getAllCPUs();
  CHECK(!cpus.empty());
  CHECK(!cpus[0].vendor().empty());
  CHECK(cpus[0].numLogicalCores() >= 1);

  CHECK(hwinfo::Memory().available() > 0);

  // Links apple/battery.cpp beside apple/cpu.cpp on macOS (patch 0002); what
  // it finds depends on the machine.
  (void)hwinfo::getAllBatteries();

  CHECK(hwinfo::unit::unit_prefix_to(1073741824ull, hwinfo::unit::IECPrefix::GIBI) == 1.0);
  CHECK(hwinfo::unit::unit_prefix_to(1500ull, hwinfo::unit::SiPrefix::KILO) == 1.5);
  CHECK(hwinfo::utils::round_to_next_power_of_2(5u) == 8u);

#ifdef HWINFO_UNIX
  // The PCI ID database that the build script embeds: its first and last
  // vendors, a device, and an ID it lacks.
  hwinfo::PCIMapper pci;
  CHECK(pci["0001"].vendor_name == "SafeNet (wrong ID)");
  CHECK(pci["ffff"].vendor_name == "Illegal Vendor ID");
  CHECK(pci["0x10de"]["0x1b80"].device_name == "GP104 [GeForce GTX 1080]");
  CHECK(pci["0000"].vendor_name == "invalid");
#endif

  std::puts("lfreist-hwinfo ok");
  return 0;
}
