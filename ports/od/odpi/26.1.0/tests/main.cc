#include <dpi.h>
#include <cstdint>

int main() {
  dpiData data{};
  dpiData_setInt64(&data, INT64_MAX);
  if (dpiData_getIsNull(&data) || dpiData_getInt64(&data) != INT64_MAX) return 1;

  dpiData_setNull(&data);
  if (!dpiData_getIsNull(&data)) return 2;

  dpiData_setInt64(&data, 0);
  if (dpiData_getIsNull(&data) || dpiData_getInt64(&data) != 0) return 3;
  return 0;
}
