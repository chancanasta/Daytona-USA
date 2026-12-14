#include "core/Pacing.h"

#include <algorithm>
#include <cmath>

namespace dusa {

FrameClock::FrameClock(double refreshHz) { pacer_.set(app::choose_pacing(refreshHz, app::PacingSettings{}), 0); }

int FrameClock::framesDue(uint64_t nowNs) {
    if (paused_) { pacer_.pause(nowNs); return 0; }     // nothing owed while paused
    if (!started_) { started_ = true; pacer_.pause(nowNs); return 0; } // the first tick only starts the clock
    return std::min(pacer_.frames(nowNs), 2);
}

void FrameClock::pause(uint64_t nowNs) {
    paused_ = true;
    pacer_.pause(nowNs);
}

void FrameClock::resume(uint64_t nowNs) {
    paused_ = false;
    started_ = true;
    pacer_.pause(nowNs);
}

Rect scaleRect(int srcW, int srcH, int dstW, int dstH, ScaleMode mode, double aspectOr0) {
    const float dw = float(dstW), dh = float(dstH);
    if (srcW <= 0 || srcH <= 0 || dstW <= 0 || dstH <= 0 || mode == ScaleMode::Stretch) return {0, 0, dw, dh};
    if (mode == ScaleMode::Integer) {
        const int k = std::max(1, std::min(dstW / srcW, dstH / srcH));
        const float w = float(srcW * k), h = float(srcH * k);
        return {std::floor((dw - w) / 2), std::floor((dh - h) / 2), w, h};
    }
    const double aspect = aspectOr0 > 0 ? aspectOr0 : 4.0 / 3.0; // the arcade screen is shown at 4:3
    float w, h;
    if (double(dstW) / double(dstH) > aspect) { h = dh; w = float(double(h) * aspect); }
    else { w = dw; h = float(double(w) / aspect); }
    return {(dw - w) / 2, (dh - h) / 2, w, h};
}

} // namespace dusa
