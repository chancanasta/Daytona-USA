// The steering models (stick curve, D-pad spring model) are ported from upstream
// daytona-arcade-recomp src/app/controls.cpp (BSD 3-Clause, (c) 2026 Ben Templeman and contributors).
#include "core/InputMapper.h"

#include <algorithm>
#include <cmath>

namespace dusa {
namespace {

float fin(float v) { return std::isfinite(v) ? v : 0.f; }

bool isAnalog(Pad p) {
    switch (p) {
        case Pad::LT: case Pad::RT:
        case Pad::LStickL: case Pad::LStickR: case Pad::LStickU: case Pad::LStickD:
        case Pad::RStickL: case Pad::RStickR: return true;
        default: return false;
    }
}

bool isDigital(Pad p) { return p != Pad::None && !isAnalog(p); }

uint8_t adc(float v01) { return uint8_t(std::lround(0x20 + std::clamp(fin(v01), 0.f, 1.f) * 0xc0)); }

} // namespace

InputMapper::InputMapper(const Settings& s) : s_(s) {}
void InputMapper::setSettings(const Settings& s) { s_ = s; }

float InputMapper::padValue(const PadState& p, Pad b) const {
    auto dz = [&](float x) {
        x = std::clamp(fin(x), 0.f, 1.f);
        return x <= s_.deadzone ? 0.f : (x - s_.deadzone) / (1.f - s_.deadzone); // rescaled: full travel still reaches 1
    };
    if (isDigital(b)) return (p.buttons & padBit(b)) ? 1.f : 0.f;
    switch (b) {
        case Pad::LT: return dz(p.lt);
        case Pad::RT: return dz(p.rt);
        case Pad::LStickL: return dz(-p.lx);
        case Pad::LStickR: return dz(p.lx);
        case Pad::LStickU: return dz(p.ly);
        case Pad::LStickD: return dz(-p.ly);
        case Pad::RStickL: return dz(-p.rx);
        case Pad::RStickR: return dz(p.rx);
        default: return 0.f;
    }
}

float InputMapper::steerFrame(float target, float push, bool padStick) {
    const bool analog = padStick; // for a pad, an analogue steering binding is its stick
    if (padStick && push == 0.f && std::fabs(target) > 0.03f && std::fabs(target) < 0.97f) {
        if (++runFrames_ == 2) midFrames_++;
    } else runFrames_ = 0;
    if (midFrames_ >= 3) seenAnalog_ = true;

    if (!s_.gamepadFix) {
        steer_ = analog ? target : steer_ + std::clamp(target - steer_, -0.12f, 0.12f); // the plain direct mapping
    } else if (push == 0.f && analog && seenAnalog_) {
        constexpr float kSpeedCut = 0.45f, kSmooth = 0.18f;
        const float v = std::clamp(speed_, 0.f, 1.2f);
        const float speedFac = 1.f / (1.f + kSpeedCut * v * v);
        const float a = std::fabs(target);
        const float u = std::clamp((a - 0.85f) / 0.15f, 0.f, 1.f);
        const float curved = std::copysign(s_.stickRange * std::pow(a, s_.stickExpo) + (1.f - s_.stickRange) * u * u * (3.f - 2.f * u), target);
        steer_ += (curved * std::sqrt(speedFac) - steer_) * kSmooth * speedFac;
    } else {
        // D-pad (or a stick that never reports in-between values) as the arcade wheel: a steady push against the
        // centring spring the game commands, which steps up with speed.
        constexpr float k0 = 7.f / 31.f, wheelWeight = 1.0f, turnIn = 0.06f, ret = 0.08f;
        constexpr int kReleaseHold = 3;
        const float k = std::max(spring_, k0);
        if (push != 0.f) { dpadHold_ = push; dpadReleaseFrames_ = 0; }
        else if (dpadReleaseFrames_ < kReleaseHold) dpadReleaseFrames_++;
        const float in = (push != 0.f || dpadReleaseFrames_ < kReleaseHold) ? dpadHold_ : target;
        const float t = std::clamp(in, -1.f, 1.f) * std::clamp(wheelWeight * std::sqrt(k0 / k), 0.f, 1.f);
        const bool out = t != 0.f && t * steer_ >= 0.f && std::fabs(t) > std::fabs(steer_);
        const float rate = out ? turnIn * std::sqrt(k0 / k) : ret * std::sqrt(k / k0);
        steer_ += std::clamp(t - steer_, -rate, rate);
    }
    return std::clamp(steer_, -1.f, 1.f);
}

void InputMapper::rebaseline() {
    haveActive_ = false;
    activeId_ = 0;
    consumeHeld_ = true;
    heldUp_ = heldDown_ = heldPause_ = chordSeen_ = false;
    chordStart_ = -1;
    chordFired_ = false;
    coinFrames_ = 0;
}

MapResult InputMapper::map(const std::vector<PadState>& pads, const std::vector<WheelState>& wheels, double now) {
    MapResult r;
    // The active device: a wheel if one is connected (the newest), otherwise the most recently used pad.
    const WheelState* w = nullptr;
    for (const auto& c : wheels) if (c.connected && (!w || c.lastActive > w->lastActive)) w = &c;
    const PadState* p = nullptr;   // the pad in use; with a wheel it still supplies Start, Coin and Pause (wheels have no Menu/View)
    for (const auto& c : pads) if (c.connected && (!p || c.lastActive > p->lastActive)) p = &c;

    if (haveActive_) { // the device the player was using is gone: pause once
        bool found = false;
        for (const auto& c : wheels) found |= c.connected && c.id == activeId_;
        for (const auto& c : pads) found |= c.connected && c.id == activeId_;
        if (!found) r.pause = true;
    }
    haveActive_ = w || p;
    activeId_ = w ? w->id : p ? p->id : 0;

    // Buttons still held from the menu that resumed the game are not game input until they have been let go.
    if (consumeHeld_) {
        const uint32_t held = (w ? w->buttons : 0u) | (p ? p->buttons : 0u);
        if (held == 0) consumeHeld_ = false;
    }

    auto val = [&](Pad b) -> float {
        if (b == Pad::None) return 0.f;
        if (w) return isDigital(b) && !consumeHeld_ && (w->buttons & padBit(b)) ? 1.f : 0.f;
        if (p) return (consumeHeld_ && isDigital(b)) ? 0.f : padValue(*p, b);
        return 0.f;
    };
    auto act = [&](Act a) {
        float v = val(s_.bind[size_t(a)]);
        if (w && p && v == 0.f && (a == Act::Start || a == Act::Coin || a == Act::Pause)) {
            const Pad b = s_.bind[size_t(a)];
            if (b != Pad::None && isDigital(b) && !consumeHeld_ && (p->buttons & padBit(b))) v = 1.f;
        }
        return v;
    };

    // Steering and pedals.
    float accel = 0.f, brake = 0.f, steer = 0.f;
    if (w) {
        steer_ = steer = std::clamp(fin(w->wheel) * (s_.steerInvert ? -1.f : 1.f), -1.f, 1.f);
        accel = fin(w->throttle);
        brake = fin(w->brake);
    } else if (p) {
        const Pad bl = s_.bind[size_t(Act::SteerLeft)], br = s_.bind[size_t(Act::SteerRight)];
        float target = act(Act::SteerRight) - act(Act::SteerLeft);
        const float dl = isDigital(bl) ? act(Act::SteerLeft) : 0.f, dr = isDigital(br) ? act(Act::SteerRight) : 0.f;
        float push = dr - dl;
        if (s_.steerInvert) { target = -target; push = -push; }
        steer = steerFrame(target, push, isAnalog(bl) || isAnalog(br));
        accel = act(Act::Accelerate);
        brake = act(Act::Brake);
    } else {
        steer_ = 0.f;
    }
    r.in.steer = uint8_t(std::lround(0x80 + steer * 0x60));
    r.in.accel = adc(accel);
    r.in.brake = adc(brake);

    // Gears shift on the press.
    const bool up = act(Act::GearUp) > 0.5f || (w && w->shiftUp), down = act(Act::GearDown) > 0.5f || (w && w->shiftDown);
    if (up && !heldUp_) gear_ = std::min(gear_ + 1, 4);
    if (down && !heldDown_) gear_ = std::max(gear_ - 1, 1);
    heldUp_ = up; heldDown_ = down;
    static const uint8_t gearValue[5] = {0, 2, 1, 6, 5}; // MAME daytona_gearbox_r: neutral, then 1-4
    r.in.in1 = uint8_t((r.in.in1 & ~0x70) | (gearValue[gear_] << 4));
    r.gear = gear_;

    // Coin: Start+View held 1 s.
    const bool startHeld = act(Act::Start) > 0.5f, pauseHeld = act(Act::Pause) > 0.5f;
    // Pause fires when View is let go, and only if Start was never down during that hold: View then Menu, or Menu then View,
    // are both the coin chord and must not open the menu.
    if (pauseHeld && !heldPause_) chordSeen_ = false;
    if (pauseHeld && startHeld) chordSeen_ = true;
    if (!pauseHeld && heldPause_ && !chordSeen_) r.pause = true;
    heldPause_ = pauseHeld;
    if (startHeld && pauseHeld) {
        if (chordStart_ < 0) chordStart_ = now;
        else if (!chordFired_ && now - chordStart_ >= 1.0) { chordFired_ = true; coinFrames_ = 3; }
    } else {
        chordStart_ = -1; chordFired_ = false;
    }

    auto low = [&](uint8_t& port, uint8_t bit, bool on) { if (on) port &= uint8_t(~bit); };
    low(r.in.in0, 0x01, act(Act::Coin) > 0.5f || coinFrames_ > 0);
    if (coinFrames_ > 0) --coinFrames_;
    low(r.in.in0, 0x10, startHeld);
    low(r.in.in0, 0x20, act(Act::View1) > 0.5f);
    low(r.in.in0, 0x40, act(Act::View2) > 0.5f);
    low(r.in.in0, 0x80, act(Act::View3) > 0.5f);
    low(r.in.in1, 0x01, act(Act::View4) > 0.5f);
    return r;
}

} // namespace dusa
