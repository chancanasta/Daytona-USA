// Frame pacing and screen placement. FrameClock wraps upstream's SDL-free app::Pacer in its default Clock mode.
#pragma once

#include "app/pacing.h"
#include "core/Settings.h"

#include <cstdint>

namespace dusa {

class FrameClock {
public:
    explicit FrameClock(double refreshHz);
    int framesDue(uint64_t nowNs);   // game frames to run this display tick: 0..2
    void pause(uint64_t nowNs);      // UI open or app suspended: nothing owed while paused
    void resume(uint64_t nowNs);     // restart the clock; no burst for the time spent paused
    bool paused() const { return paused_; }

private:
    app::Pacer pacer_;
    bool started_ = false, paused_ = false;
};

struct Rect { float x, y, w, h; };

// Where the game picture goes in a dstW x dstH target. aspectOr0 is the display aspect of the picture
// (0 = the original 4:3 for the 496x384 screen; otherwise the widescreen aspect it was widened to).
Rect scaleRect(int srcW, int srcH, int dstW, int dstH, ScaleMode mode, double aspectOr0);

} // namespace dusa
