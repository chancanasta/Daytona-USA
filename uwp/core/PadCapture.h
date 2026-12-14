// "Press a button" rebinding: what a pad is doing right now as a single Pad input, and the prompt's timing.
#pragma once

#include "core/InputMapper.h"
#include "core/Settings.h"

#include <string>

namespace dusa {

// The first input in use: a button, else a trigger past 60%, else the stick direction pushed past 60% furthest.
// Pad::None when nothing is pressed, the pad is disconnected, or the values are not finite.
Pad capturePad(const PadState&);

std::string padLabel(Pad);   // "A", "MENU", "LEFT STICK LEFT", "NOT SET", ...

// The prompt: ignores the press that opened it (waits until everything is released), then takes the next input.
class BindingCapture {
public:
    enum Result { Waiting, Captured, TimedOut };
    static constexpr double kTimeoutSeconds = 6.0;
    void start(double nowSeconds) { start_ = nowSeconds; armed_ = false; }
    Result update(const PadState&, double nowSeconds, Pad& captured);

private:
    double start_ = 0;
    bool armed_ = false;
};

} // namespace dusa
