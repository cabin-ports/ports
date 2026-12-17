#include <dpi.h>
#include <string.h>

int main(void) {
  dpiContext *context = NULL;
  dpiErrorInfo error = {0};
  const char prefix[] = "DPI-1020:";

  /* ODPI-C checks the requested version before loading Oracle Client. */
  int status = dpiContext_createWithParams(DPI_MAJOR_VERSION + 1,
                                           DPI_MINOR_VERSION, NULL,
                                           &context, &error);
  if (status != DPI_FAILURE) return 1;
  if (!error.message || error.messageLength < sizeof(prefix) - 1) return 2;
  if (memcmp(error.message, prefix, sizeof(prefix) - 1) != 0) return 3;
  return 0;
}
