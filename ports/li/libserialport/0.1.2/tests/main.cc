/* The C++ consumer of the same device-free API: version queries, port configuration
   objects, flow control mapping, argument errors, and opening a path that
   does not exist.  It opens no serial device. */
#include <libserialport.h>

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);             \
      failures++;                                                        \
    }                                                                    \
  } while (0)

int main(void) {
  /* The header's own macros: upstream's 0.1.2 header still says 0.1.1. */
  CHECK(sp_get_major_package_version() == SP_PACKAGE_VERSION_MAJOR);
  CHECK(sp_get_minor_package_version() == SP_PACKAGE_VERSION_MINOR);
  CHECK(sp_get_micro_package_version() == SP_PACKAGE_VERSION_MICRO);
  CHECK(strcmp(sp_get_package_version_string(), SP_PACKAGE_VERSION_STRING) == 0);
  CHECK(sp_get_major_package_version() == 0);
  CHECK(sp_get_minor_package_version() == 1);
  CHECK(sp_get_current_lib_version() == SP_LIB_VERSION_CURRENT);
  CHECK(sp_get_revision_lib_version() == SP_LIB_VERSION_REVISION);
  CHECK(sp_get_age_lib_version() == SP_LIB_VERSION_AGE);
  CHECK(strcmp(sp_get_lib_version_string(), SP_LIB_VERSION_STRING) == 0);

  /* A new configuration holds -1 in every field. */
  struct sp_port_config *config = NULL;
  CHECK(sp_new_config(&config) == SP_OK && config != NULL);
  int baud = 0, bits = 0, stop = 0;
  enum sp_parity parity = SP_PARITY_NONE;
  enum sp_rts rts = SP_RTS_OFF;
  enum sp_cts cts = SP_CTS_IGNORE;
  enum sp_dtr dtr = SP_DTR_OFF;
  enum sp_dsr dsr = SP_DSR_IGNORE;
  enum sp_xonxoff xon = SP_XONXOFF_DISABLED;
  CHECK(sp_get_config_baudrate(config, &baud) == SP_OK && baud == -1);
  CHECK(sp_get_config_bits(config, &bits) == SP_OK && bits == -1);
  CHECK(sp_get_config_stopbits(config, &stop) == SP_OK && stop == -1);
  CHECK(sp_get_config_parity(config, &parity) == SP_OK && (int)parity == -1);
  CHECK(sp_get_config_rts(config, &rts) == SP_OK && (int)rts == -1);
  CHECK(sp_get_config_cts(config, &cts) == SP_OK && (int)cts == -1);
  CHECK(sp_get_config_dtr(config, &dtr) == SP_OK && (int)dtr == -1);
  CHECK(sp_get_config_dsr(config, &dsr) == SP_OK && (int)dsr == -1);
  CHECK(sp_get_config_xon_xoff(config, &xon) == SP_OK && (int)xon == -1);

  /* Each setter is read back exactly. */
  CHECK(sp_set_config_baudrate(config, 115200) == SP_OK);
  CHECK(sp_set_config_bits(config, 7) == SP_OK);
  CHECK(sp_set_config_parity(config, SP_PARITY_EVEN) == SP_OK);
  CHECK(sp_set_config_stopbits(config, 2) == SP_OK);
  CHECK(sp_get_config_baudrate(config, &baud) == SP_OK && baud == 115200);
  CHECK(sp_get_config_bits(config, &bits) == SP_OK && bits == 7);
  CHECK(sp_get_config_parity(config, &parity) == SP_OK && parity == SP_PARITY_EVEN);
  CHECK(sp_get_config_stopbits(config, &stop) == SP_OK && stop == 2);

  /* Flow control maps onto the individual lines. */
  CHECK(sp_set_config_flowcontrol(config, SP_FLOWCONTROL_RTSCTS) == SP_OK);
  CHECK(sp_get_config_rts(config, &rts) == SP_OK && rts == SP_RTS_FLOW_CONTROL);
  CHECK(sp_get_config_cts(config, &cts) == SP_OK && cts == SP_CTS_FLOW_CONTROL);
  CHECK(sp_get_config_dsr(config, &dsr) == SP_OK && dsr == SP_DSR_IGNORE);
  CHECK(sp_get_config_xon_xoff(config, &xon) == SP_OK && xon == SP_XONXOFF_DISABLED);
  CHECK(sp_set_config_flowcontrol(config, SP_FLOWCONTROL_XONXOFF) == SP_OK);
  CHECK(sp_get_config_rts(config, &rts) == SP_OK && rts == SP_RTS_ON);
  CHECK(sp_get_config_cts(config, &cts) == SP_OK && cts == SP_CTS_IGNORE);
  CHECK(sp_get_config_xon_xoff(config, &xon) == SP_OK && xon == SP_XONXOFF_INOUT);
  CHECK(sp_set_config_flowcontrol(config, SP_FLOWCONTROL_DTRDSR) == SP_OK);
  CHECK(sp_get_config_dtr(config, &dtr) == SP_OK && dtr == SP_DTR_FLOW_CONTROL);
  CHECK(sp_get_config_dsr(config, &dsr) == SP_OK && dsr == SP_DSR_FLOW_CONTROL);
  CHECK(sp_get_config_xon_xoff(config, &xon) == SP_OK && xon == SP_XONXOFF_DISABLED);
  sp_free_config(config);

  /* Argument errors. */
  CHECK(sp_new_config(NULL) == SP_ERR_ARG);
  CHECK(sp_set_config_baudrate(NULL, 9600) == SP_ERR_ARG);
  CHECK(sp_get_config_baudrate(NULL, &baud) == SP_ERR_ARG);
  CHECK(sp_set_config_flowcontrol(NULL, SP_FLOWCONTROL_NONE) == SP_ERR_ARG);
  CHECK(sp_open(NULL, SP_MODE_READ) == SP_ERR_ARG);
  CHECK(sp_close(NULL) == SP_ERR_ARG);
  CHECK(sp_get_port_name(NULL) == NULL);

  struct sp_port *port = (struct sp_port *)&port;
  CHECK(sp_get_port_by_name(NULL, &port) == SP_ERR_ARG && port == NULL);
  CHECK(sp_get_port_by_name("serialport-test-nonexistent", NULL) == SP_ERR_ARG);

  /* A path that does not exist: Unix canonicalizes the name first and
     refuses it; Windows takes any name and fails at the open. */
#ifdef _WIN32
  const char *missing = "serialport-test-missing";
#else
  const char *missing = "/nonexistent/serialport-test";
#endif
  enum sp_return ret = sp_get_port_by_name(missing, &port);
#ifdef _WIN32
  CHECK(ret == SP_OK && port != NULL);
  CHECK(port != NULL && strcmp(sp_get_port_name(port), missing) == 0);
  CHECK(port != NULL && sp_open(port, SP_MODE_READ_WRITE) == SP_ERR_FAIL);
  sp_free_port(port);
#else
  CHECK(ret == SP_ERR_ARG && port == NULL);
#endif

  /* Event sets need no device. */
  struct sp_event_set *events = NULL;
  CHECK(sp_new_event_set(&events) == SP_OK && events != NULL);
  sp_free_event_set(events);

  if (failures == 0)
    puts("libserialport: ok");
  return failures != 0;
}
