#include "core/PerfMeter.h"

#include <algorithm>

namespace dusa {

void PerfMeter::tick(double now, int due, double ms) {
    s_.push_back({now, std::clamp(due, 0, 2), ms});
    while (!s_.empty() && s_.front().t <= now - 1.0) s_.pop_front();
}

PerfStats PerfMeter::stats(double now) {
    while (!s_.empty() && s_.front().t <= now - 1.0) s_.pop_front();
    PerfStats r;
    if (s_.empty()) return r;
    double msSum = 0;
    int frames = 0, framesAfterFirst = 0;
    for (size_t i = 0; i < s_.size(); ++i) {
        const Sample& x = s_[i];
        ++r.due[x.due];
        if (x.due > 0) {
            msSum += x.ms * x.due;
            frames += x.due;
            r.msWorst = std::max(r.msWorst, x.ms);
        }
        if (i > 0) framesAfterFirst += x.due;
    }
    if (frames) r.msAvg = msSum / frames;
    const double span = s_.back().t - s_.front().t;
    if (span > 0) r.fps = framesAfterFirst / span;
    return r;
}

bool HoldToggle::update(bool held, double now) {
    if (!held) { running_ = false; fired_ = false; return false; }
    if (!running_) { running_ = true; start_ = now; }
    if (!fired_ && now - start_ >= hold_) { fired_ = true; return true; }
    return false;
}

} // namespace dusa
