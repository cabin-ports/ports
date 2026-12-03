/* Checks the version, error strings, bit and float conversions, register
   mappings, and TCP and RTU contexts with their settings.  No sockets: the CI
   sandboxes may forbid them, so no context is ever connected. */
#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <modbus.h>

static int failures = 0;

#define CHECK(expr)                                                      \
  do {                                                                   \
    if (!(expr)) {                                                       \
      fprintf(stderr, "main.c:%d: check failed: %s\n", __LINE__, #expr); \
      ++failures;                                                        \
    }                                                                    \
  } while (0)

static uint32_t bits_of(float f) {
  uint32_t u;
  memcpy(&u, &f, sizeof u);
  return u;
}

static float float_of(uint32_t u) {
  float f;
  memcpy(&f, &u, sizeof f);
  return f;
}

static void version(void) {
  CHECK(libmodbus_version_major == 3);
  CHECK(libmodbus_version_minor == 2);
  CHECK(libmodbus_version_micro == 0);
  CHECK(strcmp(LIBMODBUS_VERSION_STRING, "3.2.0") == 0);
  CHECK(LIBMODBUS_VERSION_CHECK(3, 2, 0));
  CHECK(!LIBMODBUS_VERSION_CHECK(3, 2, 1));
}

static void errors(void) {
  CHECK(strcmp(modbus_strerror(EMBXILFUN), "Illegal function") == 0);
  CHECK(strcmp(modbus_strerror(EMBXGTAR), "Target device failed to respond") ==
        0);
  CHECK(strcmp(modbus_strerror(EMBBADCRC), "Invalid CRC") == 0);
  CHECK(strcmp(modbus_strerror(EMBBADSLAVE),
               "Response not from requested slave") == 0);
  CHECK(strcmp(modbus_strerror(EINVAL), strerror(EINVAL)) == 0);
}

static void bits(void) {
  static const uint8_t a5[8] = {1, 0, 1, 0, 0, 1, 0, 1};
  static const uint8_t bytes[2] = {0x0F, 0x02};
  static const uint8_t spread[10] = {1, 1, 1, 1, 0, 0, 0, 0, 0, 1};
  uint8_t b[12];

  memset(b, 9, sizeof b);
  modbus_set_bits_from_byte(b, 2, 0xA5);
  CHECK(b[1] == 9 && memcmp(b + 2, a5, 8) == 0 && b[10] == 9);
  CHECK(modbus_get_byte_from_bits(b, 2, 8) == 0xA5);
  CHECK(modbus_get_byte_from_bits(b, 2, 4) == 0x05);
  CHECK(modbus_get_byte_from_bits(b, 2, 12) == 0xA5); /* 8 bits at most */

  memset(b, 9, sizeof b);
  modbus_set_bits_from_bytes(b, 1, 10, bytes);
  CHECK(b[0] == 9 && memcmp(b + 1, spread, 10) == 0 && b[11] == 9);
}

static void words(void) {
  uint16_t w[4];
  uint8_t b[2];

  MODBUS_SET_INT32_TO_INT16(w, 0, 0x12345678);
  CHECK(w[0] == 0x1234 && w[1] == 0x5678);
  CHECK(MODBUS_GET_INT32_FROM_INT16(w, 0) == 0x12345678);
  MODBUS_SET_INT64_TO_INT16(w, 0, (int64_t) -2);
  CHECK(w[0] == 0xFFFF && w[1] == 0xFFFF && w[2] == 0xFFFF && w[3] == 0xFFFE);
  CHECK(MODBUS_GET_INT64_FROM_INT16(w, 0) == -2);
  MODBUS_SET_INT16_TO_INT8(b, 0, 0xABCD);
  CHECK(b[0] == 0xAB && b[1] == 0xCD);
  CHECK(MODBUS_GET_INT16_FROM_INT8(b, 0) == (int16_t) 0xABCD);
  CHECK(MODBUS_GET_HIGH_BYTE(0xABCD) == 0xAB && MODBUS_GET_LOW_BYTE(0xABCD) == 0xCD);
}

/* The four Modbus byte orders of the float 0x40490FDB (pi). */
static void floats(void) {
  static const uint16_t abcd[2] = {0x4049, 0x0FDB};
  static const uint16_t dcba[2] = {0xDB0F, 0x4940};
  static const uint16_t badc[2] = {0x4940, 0xDB0F};
  static const uint16_t cdab[2] = {0x0FDB, 0x4049};
  static const uint16_t one_and_half[2] = {0x3FC0, 0x0000};
  const float pi = float_of(0x40490FDBu);
  uint16_t w[2];

  modbus_set_float_abcd(pi, w);
  CHECK(memcmp(w, abcd, sizeof w) == 0);
  modbus_set_float_dcba(pi, w);
  CHECK(memcmp(w, dcba, sizeof w) == 0);
  modbus_set_float_badc(pi, w);
  CHECK(memcmp(w, badc, sizeof w) == 0);
  modbus_set_float_cdab(pi, w);
  CHECK(memcmp(w, cdab, sizeof w) == 0);
  modbus_set_float(pi, w);
  CHECK(memcmp(w, cdab, sizeof w) == 0);

  CHECK(bits_of(modbus_get_float_abcd(abcd)) == 0x40490FDBu);
  CHECK(bits_of(modbus_get_float_dcba(dcba)) == 0x40490FDBu);
  CHECK(bits_of(modbus_get_float_badc(badc)) == 0x40490FDBu);
  CHECK(bits_of(modbus_get_float_cdab(cdab)) == 0x40490FDBu);
  CHECK(bits_of(modbus_get_float(cdab)) == 0x40490FDBu);
  CHECK(modbus_get_float_abcd(one_and_half) == 1.5f);
}

static void mappings(void) {
  modbus_mapping_t *m = modbus_mapping_new(16, 8, 4, 2);
  CHECK(m != NULL);
  if (m != NULL) {
    CHECK(m->nb_bits == 16 && m->nb_input_bits == 8 && m->nb_registers == 4 &&
          m->nb_input_registers == 2);
    CHECK(m->start_bits == 0 && m->start_input_bits == 0 &&
          m->start_registers == 0 && m->start_input_registers == 0);
    CHECK(m->tab_bits[15] == 0 && m->tab_input_bits[7] == 0 &&
          m->tab_registers[3] == 0 && m->tab_input_registers[1] == 0);
    modbus_mapping_free(m);
  }

  m = modbus_mapping_new_start_address(100, 16, 200, 0, 300, 4, 400, 2);
  CHECK(m != NULL);
  if (m != NULL) {
    CHECK(m->start_bits == 100 && m->start_input_bits == 200 &&
          m->start_registers == 300 && m->start_input_registers == 400);
    CHECK(m->nb_input_bits == 0 && m->tab_input_bits == NULL);
    CHECK(m->nb_registers == 4 && m->tab_registers[3] == 0);
    modbus_mapping_free(m);
  }

  errno = 0;
  CHECK(modbus_mapping_new(-1, 0, 0, 0) == NULL && errno == EINVAL);
  errno = 0;
  CHECK(modbus_mapping_new_start_address(0, 65537, 0, 0, 0, 0, 0, 0) == NULL &&
        errno == EINVAL);
}

static void tcp(void) {
  uint32_t sec = 9, usec = 9;
  /* 15 characters, the most the context's address buffer holds. */
  modbus_t *ctx = modbus_new_tcp("192.168.100.200", 1502);
  CHECK(ctx != NULL);
  if (ctx != NULL) {
    CHECK(modbus_get_header_length(ctx) == 7);
    CHECK(modbus_get_slave(ctx) == MODBUS_TCP_SLAVE);
    CHECK(modbus_get_socket(ctx) == -1);
    CHECK(modbus_set_slave(ctx, 17) == 0 && modbus_get_slave(ctx) == 17);
    errno = 0;
    CHECK(modbus_set_slave(ctx, 248) == -1 && errno == EINVAL);
    CHECK(modbus_get_slave(ctx) == 17);
    CHECK(modbus_enable_quirks(ctx, MODBUS_QUIRK_MAX_SLAVE) == 0);
    CHECK(modbus_set_slave(ctx, 250) == 0 && modbus_get_slave(ctx) == 250);
    CHECK(modbus_disable_quirks(ctx, MODBUS_QUIRK_MAX_SLAVE) == 0);
    CHECK(modbus_set_slave(ctx, 250) == -1);

    CHECK(modbus_get_response_timeout(ctx, &sec, &usec) == 0 && sec == 0 &&
          usec == 500000);
    CHECK(modbus_get_byte_timeout(ctx, &sec, &usec) == 0 && sec == 0 &&
          usec == 500000);
    CHECK(modbus_get_indication_timeout(ctx, &sec, &usec) == 0 && sec == 0 &&
          usec == 0);
    CHECK(modbus_set_response_timeout(ctx, 2, 250000) == 0);
    CHECK(modbus_get_response_timeout(ctx, &sec, &usec) == 0 && sec == 2 &&
          usec == 250000);
    errno = 0;
    CHECK(modbus_set_response_timeout(ctx, 0, 0) == -1 && errno == EINVAL);
    CHECK(modbus_set_response_timeout(ctx, 1, 1000000) == -1);
    CHECK(modbus_set_indication_timeout(ctx, 3, 0) == 0);
    CHECK(modbus_get_indication_timeout(ctx, &sec, &usec) == 0 && sec == 3 &&
          usec == 0);

    /* The RTU settings belong to RTU contexts. */
    errno = 0;
    CHECK(modbus_rtu_get_serial_mode(ctx) == -1 && errno == EINVAL);
    modbus_free(ctx);
  }

  errno = 0;
  CHECK(modbus_new_tcp("192.168.100.2000", 1502) == NULL && errno == EINVAL);
  errno = 0;
  CHECK(modbus_new_tcp("", 1502) == NULL && errno == EINVAL);

  ctx = modbus_new_tcp_pi("localhost", "1502");
  CHECK(ctx != NULL);
  if (ctx != NULL) {
    CHECK(modbus_get_header_length(ctx) == 7);
    CHECK(modbus_get_slave(ctx) == MODBUS_TCP_SLAVE);
    modbus_free(ctx);
  }

  errno = 0;
  CHECK(modbus_get_slave(NULL) == -1 && errno == EINVAL);
}

static int rts_calls = 0;
static int rts_on = -1;

static void record_rts(modbus_t *ctx, int on) {
  (void) ctx;
  ++rts_calls;
  rts_on = on;
}

static void rtu(void) {
  modbus_t *ctx = modbus_new_rtu("/dev/ttyUSB0", 19200, 'E', 8, 1);
  CHECK(ctx != NULL);
  if (ctx != NULL) {
    CHECK(modbus_get_header_length(ctx) == 1);
    CHECK(modbus_get_slave(ctx) == -1);
    CHECK(modbus_set_slave(ctx, 247) == 0 && modbus_get_slave(ctx) == 247);
    errno = 0;
    CHECK(modbus_set_slave(ctx, MODBUS_TCP_SLAVE) == -1 && errno == EINVAL);

#if defined(__linux__) && !defined(__ANDROID__)
    CHECK(modbus_rtu_get_serial_mode(ctx) == MODBUS_RTU_RS232);
#else
    errno = 0;
    CHECK(modbus_rtu_get_serial_mode(ctx) == -1 && errno == ENOTSUP);
#endif

#if defined(_WIN32)
    errno = 0;
    CHECK(modbus_rtu_get_rts(ctx) == -1 && errno == ENOTSUP);
    errno = 0;
    CHECK(modbus_rtu_set_custom_rts(ctx, record_rts) == -1 && errno == ENOTSUP);
    errno = 0;
    CHECK(modbus_rtu_get_rts_delay(ctx) == -1 && errno == ENOTSUP);
#else
    CHECK(modbus_rtu_get_rts(ctx) == MODBUS_RTU_RTS_NONE);
    /* One 8E1 character, 11 bits, lasts 572 us at 19200 baud. */
    CHECK(modbus_rtu_get_rts_delay(ctx) == 572);
    CHECK(modbus_rtu_set_rts_delay(ctx, 1000) == 0 &&
          modbus_rtu_get_rts_delay(ctx) == 1000);
    CHECK(modbus_rtu_set_custom_rts(ctx, record_rts) == 0);
    CHECK(modbus_rtu_set_rts(ctx, MODBUS_RTU_RTS_UP) == 0);
    CHECK(modbus_rtu_get_rts(ctx) == MODBUS_RTU_RTS_UP && rts_calls == 1 &&
          rts_on == 0);
    CHECK(modbus_rtu_set_rts(ctx, MODBUS_RTU_RTS_DOWN) == 0);
    CHECK(rts_calls == 2 && rts_on == 1);
    errno = 0;
    CHECK(modbus_rtu_set_rts(ctx, 3) == -1 && errno == EINVAL && rts_calls == 2);
#endif
    modbus_free(ctx);
  }

  errno = 0;
  CHECK(modbus_new_rtu("", 19200, 'N', 8, 1) == NULL && errno == EINVAL);
  errno = 0;
  CHECK(modbus_new_rtu("/dev/ttyS0", 19200, 'X', 8, 1) == NULL &&
        errno == EINVAL);
  errno = 0;
  CHECK(modbus_new_rtu("/dev/ttyS0", 19200, 'N', 9, 1) == NULL &&
        errno == EINVAL);
  errno = 0;
  CHECK(modbus_new_rtu("/dev/ttyS0", 19200, 'N', 8, 3) == NULL &&
        errno == EINVAL);
}

int main(void) {
  version();
  errors();
  bits();
  words();
  floats();
  mappings();
  tcp();
  rtu();
  if (failures != 0) {
    fprintf(stderr, "%d check(s) failed\n", failures);
    return 1;
  }
  puts("libmodbus: all checks passed");
  return 0;
}
