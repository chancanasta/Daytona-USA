// Self-test mode for verifying the app on a machine without a person at the controls: if LocalState\selftest.txt
// exists, the app plays that input script (upstream's scripts/inputs format, plus "shot <frame>" and
// "aspect <frame> <0-3>" lines), dumps PNG frames, and writes LocalState\selftest-result.txt before it exits.
#pragma once

#include "core/InputMapper.h"
#include "core/Settings.h"
#include "runtime/m2_board.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace dusa {

class Game;
class AudioOut;
class AudioQueue;

// A minimal PNG writer (stored deflate blocks), for 0xAARRGGBB pixels. Returns false if the file cannot be written.
bool writePng(const std::string& path, const uint32_t* argb, int w, int h);

class Diag {
public:
    // dir: LocalState with trailing separator. Active only if selftest.txt is there and parses.
    bool load(const std::string& dir);
    bool active() const { return active_; }
    rt::Inputs inputs(uint64_t frame) const;
    // The aspect to switch to at this frame, or -1.
    int aspectAt(uint64_t frame) const;
    // "overlay <frame> <0|1>": the speed overlay on/off at that frame. Returns -1 when nothing is scheduled.
    int overlayAt(uint64_t frame) const;
    // "windowshot <frame>": a picture of the whole window (the back buffer) at that frame.
    bool windowShotAt(uint64_t frame) const;
    void saveWindowShot(uint64_t frame, const std::vector<uint32_t>& argb, int w, int h);
    // Called after every game frame. Returns true when the run is complete (the result file has been written).
    // rel: frames since the script's frame 0 (the game's own count minus the setup run before it).
    bool onFrame(const Game&, const AudioOut&, const AudioQueue&, double wallSeconds, uint64_t rel);
    void note(const std::string& line) { notes_.push_back(line); }

    // ---- tick-based directives, for driving the UI (ticks are display ticks since launch) ----
    // "ticks <n>": end the run after n ticks. "pad <tick> <button> [len]": a scripted pad button held len ticks (default 4).
    // "tickshot <tick>": a picture of the whole window. "usb <folder>": treat that folder under LocalState as the USB drive.
    bool hasPadScript() const;
    PadState scriptedPad(uint64_t tick, double nowSeconds);
    bool tickShotAt(uint64_t tick) const;
    void saveTickShot(uint64_t tick, const std::vector<uint32_t>& argb, int w, int h);
    std::string usbFolder() const;                 // "" if none
    bool onTick(uint64_t tick, double wallSeconds); // true once the run is complete (the result file has been written)

private:
    struct Impl;
    std::shared_ptr<Impl> p_;
    bool active_ = false;
    std::vector<std::string> notes_;
    std::string dir_;
    double t0_ = -1, lastT_ = 0, worst_ = 0, sum_ = 0;
    uint64_t n_ = 0, run0_ = 0;
    std::vector<std::string> shots_;
    bool finished_ = false;
    double lastPadActive_ = 0;
};

} // namespace dusa
