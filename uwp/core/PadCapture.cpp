#include "core/PadCapture.h"

#include <cmath>

namespace dusa {
namespace {
float fin(float v) { return std::isfinite(v) ? v : 0.f; }
constexpr float kPress = 0.6f;
}

Pad capturePad(const PadState& p) {
    if (!p.connected) return Pad::None;
    for (Pad b : {Pad::A, Pad::B, Pad::X, Pad::Y, Pad::LB, Pad::RB, Pad::Start, Pad::View, Pad::Up, Pad::Down, Pad::Left, Pad::Right})
        if (p.buttons & padBit(b)) return b;
    if (fin(p.lt) > kPress) return Pad::LT;
    if (fin(p.rt) > kPress) return Pad::RT;
    struct Dir { float v; Pad pad; };
    const Dir dirs[] = {{-fin(p.lx), Pad::LStickL}, {fin(p.lx), Pad::LStickR}, {fin(p.ly), Pad::LStickU}, {-fin(p.ly), Pad::LStickD},
                        {-fin(p.rx), Pad::RStickL}, {fin(p.rx), Pad::RStickR}};
    float best = kPress;
    Pad out = Pad::None;
    for (const Dir& d : dirs) if (d.v > best) { best = d.v; out = d.pad; }
    return out;
}

std::string padLabel(Pad p) {
    switch (p) {
        case Pad::A: return "A";
        case Pad::B: return "B";
        case Pad::X: return "X";
        case Pad::Y: return "Y";
        case Pad::LB: return "LB";
        case Pad::RB: return "RB";
        case Pad::LT: return "LT";
        case Pad::RT: return "RT";
        case Pad::Start: return "MENU";
        case Pad::View: return "VIEW";
        case Pad::Up: return "D-PAD UP";
        case Pad::Down: return "D-PAD DOWN";
        case Pad::Left: return "D-PAD LEFT";
        case Pad::Right: return "D-PAD RIGHT";
        case Pad::LStickL: return "LEFT STICK LEFT";
        case Pad::LStickR: return "LEFT STICK RIGHT";
        case Pad::LStickU: return "LEFT STICK UP";
        case Pad::LStickD: return "LEFT STICK DOWN";
        case Pad::RStickL: return "RIGHT STICK LEFT";
        case Pad::RStickR: return "RIGHT STICK RIGHT";
        default: return "NOT SET";
    }
}

BindingCapture::Result BindingCapture::update(const PadState& p, double now, Pad& captured) {
    if (now - start_ >= kTimeoutSeconds) return TimedOut;
    const Pad pressed = capturePad(p);
    if (!armed_) {
        if (pressed == Pad::None) armed_ = true;
        return Waiting;
    }
    if (pressed == Pad::None) return Waiting;
    captured = pressed;
    return Captured;
}

} // namespace dusa
