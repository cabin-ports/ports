#include <dpi.h>
#include <stdint.h>

int main(void) {
  dpiData data = {0};
  dpiData_setNull(&data);
  if (!dpiData_getIsNull(&data)) return 1;

  dpiData_setInt64(&data, INT64_MIN);
  if (dpiData_getIsNull(&data)) return 2;
  if (dpiData_getInt64(&data) != INT64_MIN) return 3;
  return 0;
}
