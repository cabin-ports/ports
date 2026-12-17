#include <dpi.h>
#include <cstring>

int main() {
  dpiContext* context = nullptr;
  dpiErrorInfo error{};
  const char prefix[] = "DPI-1020:";

  int status = dpiContext_createWithParams(DPI_MAJOR_VERSION,
                                           DPI_MINOR_VERSION + 1, nullptr,
                                           &context, &error);
  if (status != DPI_FAILURE) return 1;
  if (!error.message || error.messageLength < sizeof(prefix) - 1) return 2;
  if (std::memcmp(error.message, prefix, sizeof(prefix) - 1) != 0) return 3;
  return 0;
}
