// Turns Xbox pad / racing wheel state into the arcade I/O board's inputs (rt::Inputs).
// The steering models are upstream's (src/app/controls.cpp, BSD-3), minus SDL.
#pragma once

#include "core/Settings.h"
#include "runtime/m2_board.h"

#include <cstdint>
#include <vector>

namespace dusa {

constexpr uint32_t padBit(Pad p) { return 1u << unsigned(p); } // digital Pads A..Right only (bits 0..13)

struct PadState {
    uint64_t id = 0;
    bool connected = false;
    float lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0; // sticks -1..1 (y up positive), triggers 0..1
    uint32_t buttons = 0;                                  // padBit() per held digital button
    double lastActive = 0;
};

struct WheelState {
    uint64_t id = 0;
    bool connected = false;
    float wheel = 0;                // -1 full left .. 1 full right
    float throttle = 0, brake = 0;  // 0..1
    uint32_t buttons = 0;           // padBit() layout, so the same bindings apply
    bool shiftUp = false, shiftDown = false;
    double lastActive = 0;
};

struct MapResult {
    rt::Inputs in;
    bool pause = false; // one-shot: View pressed, or the active device just disconnected
    int gear = 1;       // 1..4
};

class InputMapper {
public:
    explicit InputMapper(const Settings&);
    void setSettings(const Settings&);
    // From the game's memory (upstream main.cpp): car speed 0..~1.2 and the wheel's centring spring.
    void setGameState(float speed, float spring) { speed_ = speed; spring_ = spring; }
    // The player is back in the race (after a pause, a new game or a controller change): forget the old active device and
    // ignore digital buttons that are still held from the menu until they are released.
    void rebaseline();
    MapResult map(const std::vector<PadState>&, const std::vector<WheelState>&, double nowSeconds);

private:
    struct Dev;
    float padValue(const PadState&, Pad) const;
    float steerFrame(float target, float push, bool padStick);

    Settings s_;
    float speed_ = 0.f, spring_ = 7.f / 31.f;
    // steering model state (upstream Controls)
    float steer_ = 0.f, dpadHold_ = 0.f;
    int dpadReleaseFrames_ = 0, runFrames_ = 0, midFrames_ = 0;
    bool seenAnalog_ = false;
    // edges and chords
    int gear_ = 1;
    bool heldUp_ = false, heldDown_ = false, heldPause_ = false, chordSeen_ = false;
    bool consumeHeld_ = false;   // after rebaseline(): digital buttons count as released until the device shows none held
    bool haveActive_ = false;
    uint64_t activeId_ = 0;
    double chordStart_ = -1;
    bool chordFired_ = false;
    int coinFrames_ = 0;
};

} // namespace dusa
