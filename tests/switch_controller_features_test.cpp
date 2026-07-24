#include "streaming/ControllerFeatures.hpp"

#include <cassert>

int main() {
  assert(limelightControllerType(ControllerEmulationMode::Xbox) == LI_CTYPE_XBOX);
  assert(limelightControllerType(ControllerEmulationMode::Nintendo) == LI_CTYPE_NINTENDO);

  const auto caps = limelightControllerCapabilities();
  assert((caps & LI_CCAP_RUMBLE) != 0);
  assert((caps & LI_CCAP_TRIGGER_RUMBLE) != 0);
  assert((caps & LI_CCAP_ACCEL) != 0);
  assert((caps & LI_CCAP_GYRO) != 0);
}
