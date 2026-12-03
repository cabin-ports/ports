// The C++ consumer: every public header from C++ (dev.h needs the patch that
// closes its extern "C" block), the options object built the C++ way, and
// opening several ports that do not exist.  It opens no real device and
// asserts nothing about the host's ports.
#include <sercomm/sercomm.h>

#include <cstdio>
#include <cstring>
#include <string>

static int ok = 1;

static void check(bool pass, const char *what) {
    if (!pass) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

int main() {
    check(std::strcmp(sererr_last(), "Success") == 0, "initial last error");
    check(std::string(ser_version()) == "1.3.2", "ser_version");

    ser_opts_t opts = SER_OPTS_INIT;
    check(opts.port == NULL && opts.baudrate == 0 &&
          opts.bytesz == SER_BYTESZ_8 && opts.parity == SER_PAR_NONE &&
          opts.stopbits == SER_STOPB_ONE, "SER_OPTS_INIT");

    ser_dev_list_t tail = { { "COM2", 7, 8 }, NULL };
    ser_dev_list_t head = { { "COM1", 5, 6 }, &tail };
    unsigned pids = 0;
    for (ser_dev_list_t *it = &head; it != NULL; it = it->next) pids = pids * 10 + it->dev.pid;
    check(pids == 68, "device list walk");

    const char *const ports[] = { "no-such-sercomm-port", "sercomm-absent-1", "sercomm-absent-2" };
    for (size_t i = 0; i < sizeof(ports) / sizeof(ports[0]); i++) {
        ser_t *ser = ser_create();
        check(ser != NULL, "ser_create");
        if (ser == NULL) continue;
        opts.port = ports[i];
        opts.baudrate = 9600;
        opts.parity = SER_PAR_EVEN;
        opts.stopbits = SER_STOPB_TWO;
        opts.bytesz = SER_BYTESZ_7;
        check(ser_open(ser, &opts) == SER_ENODEV, "open of a missing port is SER_ENODEV");
        check(std::strcmp(sererr_last(), "No such device") == 0, "missing port error text");
        ser_destroy(ser);
    }

#if defined(_WIN32) || defined(__APPLE__)
    /* The result depends on the host's devices; calling it links the device backend. */
    ser_dev_list_destroy(ser_dev_list_get());
#endif

    if (ok) std::puts("ok");
    return ok ? 0 : 1;
}
