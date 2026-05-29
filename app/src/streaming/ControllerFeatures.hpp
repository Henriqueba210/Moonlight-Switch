#pragma once

#include "Limelight.h"
#include <cstdint>

#ifdef LI_CTYPE_SWITCH
#error "moonlight-common-c now defines LI_CTYPE_SWITCH; revisit Polaris controller mapping."
#endif

enum class ControllerEmulationMode : int {
    Xbox = 0,
    Nintendo = 1,
};

inline uint8_t limelightControllerType(ControllerEmulationMode mode) {
    switch (mode) {
        case ControllerEmulationMode::Nintendo:
            return LI_CTYPE_NINTENDO;
        case ControllerEmulationMode::Xbox:
        default:
            return LI_CTYPE_XBOX;
    }
}

inline uint8_t limelightControllerCapabilities() {
    return LI_CCAP_RUMBLE | LI_CCAP_TRIGGER_RUMBLE | LI_CCAP_ACCEL | LI_CCAP_GYRO;
}
