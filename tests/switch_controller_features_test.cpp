#include "streaming/ControllerFeatures.hpp"
#include "borealis/platforms/switch/switch_rumble.hpp"
#include <cassert>
#include <cmath>

int main() {
    assert(limelightControllerType(ControllerEmulationMode::Xbox) == LI_CTYPE_XBOX);
    assert(limelightControllerType(ControllerEmulationMode::Nintendo) == LI_CTYPE_NINTENDO);

    const auto caps = limelightControllerCapabilities();
    assert((caps & LI_CCAP_RUMBLE) != 0);
    assert((caps & LI_CCAP_TRIGGER_RUMBLE) != 0);
    assert((caps & LI_CCAP_ACCEL) != 0);
    assert((caps & LI_CCAP_GYRO) != 0);

    const auto stopped = brls::platform::switchRumbleValue(0, 0);
    assert(stopped.amp_low == 0.0f);
    assert(stopped.amp_high == 0.0f);
    assert(stopped.freq_low == 160.0f);
    assert(stopped.freq_high == 320.0f);

    const auto half = brls::platform::switchRumbleValue(32768, 65535);
    assert(std::fabs(half.amp_low - 0.5000076f) < 0.0001f);
    assert(half.amp_high == 1.0f);
    assert(half.freq_low == 160.0f);
    assert(half.freq_high == 320.0f);

    const auto clamped = brls::platform::switchRumbleValue(65535, 65535, 2.0f);
    assert(clamped.amp_low == 1.0f);
    assert(clamped.amp_high == 1.0f);
}
