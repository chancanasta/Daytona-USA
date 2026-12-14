#include "app/Gamepads.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Gaming.Input.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

namespace gi = winrt::Windows::Gaming::Input;

namespace dusa {
namespace {

uint32_t padButtons(gi::GamepadButtons b, double lt, double rt) {
    uint32_t m = 0;
    auto set = [&](bool on, Pad p) { if (on) m |= padBit(p); };
    auto has = [&](gi::GamepadButtons f) { return (b & f) == f; };
    set(has(gi::GamepadButtons::A), Pad::A);
    set(has(gi::GamepadButtons::B), Pad::B);
    set(has(gi::GamepadButtons::X), Pad::X);
    set(has(gi::GamepadButtons::Y), Pad::Y);
    set(has(gi::GamepadButtons::LeftShoulder), Pad::LB);
    set(has(gi::GamepadButtons::RightShoulder), Pad::RB);
    set(lt > 0.5, Pad::LT);
    set(rt > 0.5, Pad::RT);
    set(has(gi::GamepadButtons::Menu), Pad::Start);
    set(has(gi::GamepadButtons::View), Pad::View);
    set(has(gi::GamepadButtons::DPadUp), Pad::Up);
    set(has(gi::GamepadButtons::DPadDown), Pad::Down);
    set(has(gi::GamepadButtons::DPadLeft), Pad::Left);
    set(has(gi::GamepadButtons::DPadRight), Pad::Right);
    return m;
}

uint64_t stableId(void* p) { return uint64_t(reinterpret_cast<uintptr_t>(p)); }

} // namespace

struct Gamepads::Impl {
    std::mutex mu;
    std::vector<gi::Gamepad> pads;
    std::vector<gi::RacingWheel> wheels;
    std::map<uint64_t, double> lastActivePad, lastActiveWheel;
    std::map<uint64_t, uint32_t> lastSig; // a cheap change signature per device, for "newest active"
    winrt::event_token addedPad, removedPad, addedWheel, removedWheel;
};

Gamepads::Gamepads() : impl_(new Impl) {
    auto* I = impl_;
    for (auto const& g : gi::Gamepad::Gamepads()) I->pads.push_back(g);
    for (auto const& w : gi::RacingWheel::RacingWheels()) I->wheels.push_back(w);
    I->addedPad = gi::Gamepad::GamepadAdded([I](auto&&, gi::Gamepad const& g) { std::lock_guard<std::mutex> l(I->mu); I->pads.push_back(g); });
    I->removedPad = gi::Gamepad::GamepadRemoved([I](auto&&, gi::Gamepad const& g) {
        std::lock_guard<std::mutex> l(I->mu);
        I->pads.erase(std::remove(I->pads.begin(), I->pads.end(), g), I->pads.end());
    });
    I->addedWheel = gi::RacingWheel::RacingWheelAdded([I](auto&&, gi::RacingWheel const& w) { std::lock_guard<std::mutex> l(I->mu); I->wheels.push_back(w); });
    I->removedWheel = gi::RacingWheel::RacingWheelRemoved([I](auto&&, gi::RacingWheel const& w) {
        std::lock_guard<std::mutex> l(I->mu);
        I->wheels.erase(std::remove(I->wheels.begin(), I->wheels.end(), w), I->wheels.end());
    });
}

Gamepads::~Gamepads() {
    gi::Gamepad::GamepadAdded(impl_->addedPad);
    gi::Gamepad::GamepadRemoved(impl_->removedPad);
    gi::RacingWheel::RacingWheelAdded(impl_->addedWheel);
    gi::RacingWheel::RacingWheelRemoved(impl_->removedWheel);
    delete impl_;
}

void Gamepads::poll(double now, std::vector<PadState>& pads, std::vector<WheelState>& wheels) {
    std::vector<gi::Gamepad> gp;
    std::vector<gi::RacingWheel> rw;
    {
        std::lock_guard<std::mutex> l(impl_->mu);
        gp = impl_->pads;
        rw = impl_->wheels;
    }
    pads.clear();
    wheels.clear();
    for (auto const& g : gp) {
        const auto r = g.GetCurrentReading();
        PadState s;
        s.id = stableId(winrt::get_abi(g));
        s.connected = true;
        s.lx = float(r.LeftThumbstickX); s.ly = float(r.LeftThumbstickY);
        s.rx = float(r.RightThumbstickX); s.ry = float(r.RightThumbstickY);
        s.lt = float(r.LeftTrigger); s.rt = float(r.RightTrigger);
        s.buttons = padButtons(r.Buttons, r.LeftTrigger, r.RightTrigger);
        // "active" = something is held or a stick is off centre
        const bool active = s.buttons || std::fabs(s.lx) > 0.3f || std::fabs(s.ly) > 0.3f || std::fabs(s.rx) > 0.3f || s.lt > 0.3f || s.rt > 0.3f;
        double& la = impl_->lastActivePad[s.id];
        if (active) la = now;
        s.lastActive = la;
        pads.push_back(s);
    }
    for (auto const& w : rw) {
        const auto r = w.GetCurrentReading();
        WheelState s;
        s.id = stableId(winrt::get_abi(w));
        s.connected = true;
        s.wheel = float(r.Wheel);
        s.throttle = float(r.Throttle);
        s.brake = float(r.Brake);
        // wheel buttons: paddles for gear, the rest follow the gamepad bit layout where WGI names them
        s.shiftUp = (r.Buttons & gi::RacingWheelButtons::NextGear) == gi::RacingWheelButtons::NextGear;
        s.shiftDown = (r.Buttons & gi::RacingWheelButtons::PreviousGear) == gi::RacingWheelButtons::PreviousGear;
        auto has = [&](gi::RacingWheelButtons f) { return (r.Buttons & f) == f; };
        if (has(gi::RacingWheelButtons::Button1)) s.buttons |= padBit(Pad::A);
        if (has(gi::RacingWheelButtons::Button2)) s.buttons |= padBit(Pad::B);
        if (has(gi::RacingWheelButtons::Button3)) s.buttons |= padBit(Pad::X);
        if (has(gi::RacingWheelButtons::Button4)) s.buttons |= padBit(Pad::Y);
        if (has(gi::RacingWheelButtons::DPadUp)) s.buttons |= padBit(Pad::Up);
        if (has(gi::RacingWheelButtons::DPadDown)) s.buttons |= padBit(Pad::Down);
        if (has(gi::RacingWheelButtons::DPadLeft)) s.buttons |= padBit(Pad::Left);
        if (has(gi::RacingWheelButtons::DPadRight)) s.buttons |= padBit(Pad::Right);
        const bool active = std::fabs(s.wheel) > 0.05f || s.throttle > 0.05f || s.brake > 0.05f || s.buttons || s.shiftUp || s.shiftDown;
        double& la = impl_->lastActiveWheel[s.id];
        if (active) la = now;
        s.lastActive = la;
        wheels.push_back(s);
    }
}

} // namespace dusa
