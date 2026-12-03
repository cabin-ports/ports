// Uses the C API from C++: version, error strings, float and bit conversions,
// a register mapping, and TCP and RTU contexts.  No sockets: the CI sandboxes
// may forbid them, so no context is ever connected.
#include <modbus.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void check(bool ok, int line, const char* what) {
  if (!ok) {
    std::fprintf(stderr, "main.cc:%d: check failed: %s\n", line, what);
    ++failures;
  }
}

#define CHECK(expr) check((expr), __LINE__, #expr)

int rts_calls = 0;
int rts_on = -1;

}  // namespace

extern "C" {
static void record_rts(modbus_t*, int on) {
  ++rts_calls;
  rts_on = on;
}
}

int main() {
  CHECK(libmodbus_version_major == 3 && libmodbus_version_minor == 2 &&
        libmodbus_version_micro == 0);
  CHECK(std::string(LIBMODBUS_VERSION_STRING) == "3.2.0");
  CHECK(std::string(modbus_strerror(EMBXILADD)) == "Illegal data address");
  CHECK(std::string(modbus_strerror(EMBMDATA)) == "Too many data");

  // 0x40490FDB (pi) in the word-swapped CDAB order and the reversed DCBA one.
  const uint32_t pi_bits = 0x40490FDBu;
  float pi;
  std::memcpy(&pi, &pi_bits, sizeof pi);
  uint16_t w[2] = {0, 0};
  modbus_set_float_cdab(pi, w);
  CHECK(w[0] == 0x0FDB && w[1] == 0x4049);
  const float back = modbus_get_float_cdab(w);
  CHECK(std::memcmp(&back, &pi_bits, sizeof back) == 0);
  modbus_set_float_dcba(pi, w);
  CHECK(w[0] == 0xDB0F && w[1] == 0x4940);

  uint8_t bits[8] = {0};
  modbus_set_bits_from_byte(bits, 0, 0x81);
  CHECK(bits[0] == 1 && bits[1] == 0 && bits[6] == 0 && bits[7] == 1);
  CHECK(modbus_get_byte_from_bits(bits, 0, 8) == 0x81);

  modbus_mapping_t* m =
      modbus_mapping_new_start_address(10, 8, 0, 0, 40, 3, 0, 0);
  CHECK(m != NULL);
  if (m != NULL) {
    CHECK(m->start_bits == 10 && m->nb_bits == 8 && m->start_registers == 40 &&
          m->nb_registers == 3 && m->tab_input_registers == NULL);
    m->tab_registers[2] = 0xBEEF;
    CHECK(m->tab_registers[0] == 0 && m->tab_registers[2] == 0xBEEF);
    modbus_mapping_free(m);
  }

  modbus_t* tcp = modbus_new_tcp_pi("::1", "1502");
  CHECK(tcp != NULL);
  if (tcp != NULL) {
    CHECK(modbus_get_header_length(tcp) == 7);
    CHECK(modbus_set_slave(tcp, 1) == 0 && modbus_get_slave(tcp) == 1);
    uint32_t sec = 9, usec = 9;
    CHECK(modbus_set_byte_timeout(tcp, 0, 0) == 0);
    CHECK(modbus_get_byte_timeout(tcp, &sec, &usec) == 0 && sec == 0 &&
          usec == 0);
    modbus_free(tcp);
  }

  modbus_t* rtu = modbus_new_rtu("COM3", 9600, 'N', 8, 1);
  CHECK(rtu != NULL);
  if (rtu != NULL) {
    CHECK(modbus_get_header_length(rtu) == 1);
#if defined(_WIN32)
    errno = 0;
    CHECK(modbus_rtu_set_custom_rts(rtu, record_rts) == -1 && errno == ENOTSUP);
#else
    // One 8N1 character, 10 bits, lasts 1041 us at 9600 baud.
    CHECK(modbus_rtu_get_rts_delay(rtu) == 1041);
    CHECK(modbus_rtu_set_custom_rts(rtu, record_rts) == 0);
    CHECK(modbus_rtu_set_rts(rtu, MODBUS_RTU_RTS_DOWN) == 0);
    CHECK(rts_calls == 1 && rts_on == 1);
#endif
    modbus_free(rtu);
  }

  if (failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("libmodbus (C++): all checks passed");
  return 0;
}
