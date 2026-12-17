// The default consumer links both libraries. Only use their distinct
// conversion APIs here, and test each EntityID in its own program.
#include <dis6/utils/Conversion.h>
#include <dis7/utils/ConversionUtils.h>

#include <cmath>

int main() {
  if (DIS::Convert::MakeArticulationParameterType(3, 7) != 103)
    return 1;

  const double pitch = DIS::ConversionUtils::getPitchFromEuler(0, 0, 0, 0);
  return std::abs(pitch - 90) < 1e-10 ? 0 : 2;
}
