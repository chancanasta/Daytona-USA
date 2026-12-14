// Windows.Gaming.Input: every connected gamepad and racing wheel, as the plain states InputMapper takes.
#pragma once

#include "core/InputMapper.h"

#include <vector>

namespace dusa {

class Gamepads {
public:
    Gamepads();
    ~Gamepads();
    // Polls every device now. Disconnected devices are dropped from the lists (the mapper sees the loss).
    void poll(double nowSeconds, std::vector<PadState>& pads, std::vector<WheelState>& wheels);

private:
    struct Impl;
    Impl* impl_;
};

} // namespace dusa
