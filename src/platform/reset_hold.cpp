#include "platform/reset_hold.h"

#include <algorithm>

namespace rally::platform {

bool ResetHold::update(bool down, int steps, bool paused) {
    if (!down) {
        count_ = 0;
        fired_ = false;
        return false;
    }
    if (fired_) {
        return false;
    }
    if (paused) {
        count_ = 0;
        return false;
    }
    count_ = std::min(count_ + std::max(steps, 0), kResetHoldSteps);
    if (count_ >= kResetHoldSteps) {
        fired_ = true;
        count_ = 0;
        return true;
    }
    return false;
}

} // namespace rally::platform
