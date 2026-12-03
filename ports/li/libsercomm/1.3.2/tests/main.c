/* The C consumer: the version, error codes and their values, the default
   options object, the device list type and its iteration macro, the last
   error text, and opening a port that does not exist.  It opens no real
   device and asserts nothing about the host's ports. */
#include <sercomm/sercomm.h>

#include <stdio.h>
#include <string.h>

#ifndef SER_STATIC
#error "config.h is the static build's"
#endif

static int ok = 1;

static void check(int pass, const char *what) {
    if (!pass) {
        fprintf(stderr, "FAIL: %s\n", what);
        ok = 0;
    }
}

int main(void) {
    ser_opts_t opts = SER_OPTS_INIT;
    ser_t *ser;
    int32_t r;
    ser_dev_list_t c = { { "COM3", 0x1234, 0xabcd }, NULL };
    ser_dev_list_t b = { { "/dev/ttyB", 2, 0 }, &c };
    ser_dev_list_t a = { { "/dev/ttyA", 1, 0 }, &b };
    ser_dev_list_t *it;
    unsigned sum = 0;
    int n = 0;

    /* The error text starts as "Success" until something sets it. */
    check(strcmp(sererr_last(), "Success") == 0, "initial last error");

    check(strcmp(ser_version(), "1.3.2") == 0, "ser_version");
    check(strcmp(SER_VERSION, "1.3.2") == 0, "SER_VERSION");

    check(SER_EFAIL == -1 && SER_EINVAL == -2 && SER_EDISCONN == -3 &&
          SER_ETIMEDOUT == -4 && SER_ENODEV == -5 && SER_EBUSY == -6 &&
          SER_ENOTSUP == -7 && SER_EEMPTY == -8, "error codes");

    check(opts.port == NULL && opts.baudrate == 0 &&
          opts.bytesz == SER_BYTESZ_8 && opts.parity == SER_PAR_NONE &&
          opts.stopbits == SER_STOPB_ONE &&
          opts.timeouts.rd == SER_NO_TIMEOUT &&
          opts.timeouts.wr == SER_NO_TIMEOUT, "SER_OPTS_INIT");
    check(SER_BYTESZ_7 == 1 && SER_BYTESZ_6 == 2 && SER_BYTESZ_5 == 3 &&
          SER_PAR_ODD == 1 && SER_PAR_SPACE == 4 &&
          SER_STOPB_ONE5 == 1 && SER_STOPB_TWO == 2 &&
          SER_QUEUE_IN == 0 && SER_QUEUE_OUT == 1 && SER_QUEUE_ALL == 2,
          "option enumerators");

    check(SER_DEV_PATH_SZ == 128U && sizeof(a.dev.path) == 128U,
          "SER_DEV_PATH_SZ");
    check(SER_DEV_EVT_ADDED == 0 && SER_DEV_EVT_REMOVED == 1, "events");
    ser_dev_list_foreach(it, &a) {
        sum += it->dev.vid;
        n++;
    }
    check(n == 3 && sum == 1U + 2U + 0x1234U, "ser_dev_list_foreach");
    check(strcmp(c.dev.path, "COM3") == 0 && c.dev.pid == 0xabcd,
          "ser_dev_t fields");

    ser = ser_create();
    check(ser != NULL, "ser_create");
    if (ser != NULL) {
        opts.port = "no-such-sercomm-port";
        opts.baudrate = 115200;
        r = ser_open(ser, &opts);
        check(r == SER_ENODEV, "open of a missing port is SER_ENODEV");
        check(strcmp(sererr_last(), "No such device") == 0,
              "missing port error text");
        ser_destroy(ser);
    }

#if defined(_WIN32) || defined(__APPLE__)
    /* The result depends on the host's devices; calling it links the device backend. */
    ser_dev_list_destroy(ser_dev_list_get());
#endif

    if (ok) puts("ok");
    return ok ? 0 : 1;
}
