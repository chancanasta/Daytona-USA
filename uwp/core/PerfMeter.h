// Frame-pacing statistics for the speed overlay: what the game actually runs at, and how much headroom each frame leaves.
#pragma once

#include <deque>

namespace dusa {

struct PerfStats {
    double fps = 0;        // game frames per second over the last second
    double msAvg = 0;      // average cost of running one game frame (emulation), ms
    double msWorst = 0;    // worst of those in the window
    int due[3] = {0, 0, 0};// display ticks in the window that owed 0, 1 or 2 game frames
    double queuedMs = 0;   // audio queued (filled in by the app from AudioQueue)
    double ratio = 1;      // audio playback ratio
    unsigned underruns = 0;
};

class PerfMeter {
public:
    // Once per display tick: the frames the clock owed, and the ms each took to run (ignored when none were due).
    void tick(double nowSeconds, int framesDue, double msPerFrame);
    PerfStats stats(double nowSeconds);   // over the last second

private:
    struct Sample { double t; int due; double ms; };
    std::deque<Sample> s_;
};

// True once when `held` has been true for holdSeconds without a break; again only after a release.
class HoldToggle {
public:
    explicit HoldToggle(double holdSeconds) : hold_(holdSeconds) {}
    bool update(bool held, double nowSeconds);

private:
    double hold_, start_ = 0;
    bool running_ = false, fired_ = false;
};

} // namespace dusa
