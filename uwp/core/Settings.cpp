#include "core/Settings.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>

namespace dusa {
namespace {

constexpr const char* kActNames[] = {"steerLeft", "steerRight", "accelerate", "brake", "gearUp", "gearDown",
                                     "view1", "view2", "view3", "view4", "start", "coin", "pause"};
constexpr const char* kPadNames[] = {"a", "b", "x", "y", "lb", "rb", "lt", "rt", "start", "view", "up", "down", "left",
                                     "right", "lstickl", "lstickr", "lsticku", "lstickd", "rstickl", "rstickr", "none"};
static_assert(std::size(kActNames) == size_t(Act::kCount));
static_assert(std::size(kPadNames) == size_t(Pad::kCount));

constexpr const char* kAspectNames[] = {"original", "16:10", "16:9", "21:9"};
constexpr const char* kScaleNames[] = {"fit", "integer", "stretch"};

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

template <size_t N>
bool parseEnum(std::string_view v, const char* const (&names)[N], size_t& out) {
    for (size_t i = 0; i < N; ++i)
        if (v == names[i]) { out = i; return true; }
    return false;
}

bool parseBool(std::string_view v, bool& out) {
    if (v == "1" || v == "true") { out = true; return true; }
    if (v == "0" || v == "false") { out = false; return true; }
    return false;
}

bool parseFloat(std::string_view v, float& out) {
    float f = 0;
    auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), f);
    if (ec != std::errc() || p != v.data() + v.size() || !std::isfinite(f)) return false;
    out = f;
    return true;
}

bool parseInt(std::string_view v, int& out) {
    int i = 0;
    auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), i);
    if (ec != std::errc() || p != v.data() + v.size()) return false;
    out = i;
    return true;
}

void setFloat(float& field, std::string_view v, float lo, float hi) {
    float f;
    if (parseFloat(v, f)) field = std::clamp(f, lo, hi);
}

std::string fmt(float f) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.9g", double(f));
    return buf;
}

} // namespace

Settings defaultSettings() {
    Settings s;
    s.bind.fill(Pad::None);
    auto b = [&](Act a, Pad p) { s.bind[size_t(a)] = p; };
    b(Act::SteerLeft, Pad::LStickL);
    b(Act::SteerRight, Pad::LStickR);
    b(Act::Accelerate, Pad::RT);
    b(Act::Brake, Pad::LT);
    b(Act::GearUp, Pad::RB);
    b(Act::GearDown, Pad::LB);
    b(Act::View1, Pad::A);
    b(Act::View2, Pad::B);
    b(Act::View3, Pad::X);
    b(Act::View4, Pad::Y);
    b(Act::Start, Pad::Start);
    b(Act::Coin, Pad::View);
    b(Act::Pause, Pad::Start);   // shares Menu with Start: Start is held for the game, Pause fires when it is let go
    return s;
}

Settings readSettings(std::string_view ini) {
    Settings s = defaultSettings();
    while (!ini.empty()) {
        const size_t nl = ini.find('\n');
        std::string_view line = trim(ini.substr(0, nl));
        ini = nl == std::string_view::npos ? std::string_view{} : ini.substr(nl + 1);
        const size_t eq = line.find('=');
        if (eq == std::string_view::npos) continue;
        const std::string_view key = trim(line.substr(0, eq)), val = trim(line.substr(eq + 1));
        size_t e = 0;
        int i = 0;
        bool bv = false;
        if (key == "aspect") { if (parseEnum(val, kAspectNames, e)) s.aspect = Aspect(e); }
        else if (key == "hudEdges") { if (parseBool(val, bv)) s.hudEdges = bv; }
        else if (key == "stretchBackdrop") { if (parseBool(val, bv)) s.stretchBackdrop = bv; }
        else if (key == "scale") { if (parseEnum(val, kScaleNames, e)) s.scale = ScaleMode(e); }
        else if (key == "smoothing") { if (parseBool(val, bv)) s.smoothing = bv; }
        else if (key == "crt") { if (parseBool(val, bv)) s.crt = bv; }
        else if (key == "drawDistance") { if (parseInt(val, i)) s.drawDistance = std::clamp(i, -2, 2); }
        else if (key == "volume") setFloat(s.volume, val, 0.f, 1.f);
        else if (key == "music") setFloat(s.music, val, 0.f, 1.f);
        else if (key == "effects") setFloat(s.effects, val, 0.f, 1.f);
        else if (key == "deadzone") setFloat(s.deadzone, val, 0.f, 0.5f);
        else if (key == "stickRange") setFloat(s.stickRange, val, 0.1f, 1.f);
        else if (key == "stickExpo") setFloat(s.stickExpo, val, 1.f, 4.f);
        else if (key == "gamepadFix") { if (parseBool(val, bv)) s.gamepadFix = bv; }
        else if (key == "steerInvert") { if (parseBool(val, bv)) s.steerInvert = bv; }
        else if (key.substr(0, 5) == "bind.") {
            size_t a = 0, p = 0;
            const std::string_view name = key.substr(5);
            bool found = false;
            for (a = 0; a < size_t(Act::kCount); ++a)
                if (name == kActNames[a]) { found = true; break; }
            if (found && parseEnum(val, kPadNames, p)) s.bind[a] = Pad(p);
        }
    }
    return s;
}

std::string writeSettings(const Settings& s) {
    auto b = [](bool v) { return v ? "1" : "0"; };
    std::string o;
    o += std::string("aspect=") + kAspectNames[size_t(s.aspect)] + "\n";
    o += std::string("hudEdges=") + b(s.hudEdges) + "\n";
    o += std::string("stretchBackdrop=") + b(s.stretchBackdrop) + "\n";
    o += std::string("scale=") + kScaleNames[size_t(s.scale)] + "\n";
    o += std::string("smoothing=") + b(s.smoothing) + "\n";
    o += std::string("crt=") + b(s.crt) + "\n";
    o += "drawDistance=" + std::to_string(s.drawDistance) + "\n";
    o += "volume=" + fmt(s.volume) + "\n";
    o += "music=" + fmt(s.music) + "\n";
    o += "effects=" + fmt(s.effects) + "\n";
    o += "deadzone=" + fmt(s.deadzone) + "\n";
    o += "stickRange=" + fmt(s.stickRange) + "\n";
    o += "stickExpo=" + fmt(s.stickExpo) + "\n";
    o += std::string("gamepadFix=") + b(s.gamepadFix) + "\n";
    o += std::string("steerInvert=") + b(s.steerInvert) + "\n";
    for (size_t a = 0; a < size_t(Act::kCount); ++a)
        o += std::string("bind.") + kActNames[a] + "=" + kPadNames[size_t(s.bind[a])] + "\n";
    return o;
}

double aspectRatio(Aspect a) {
    switch (a) {
        case Aspect::W16x10: return 16.0 / 10.0;
        case Aspect::W16x9: return 16.0 / 9.0;
        case Aspect::W21x9: return 21.0 / 9.0;
        default: return 0.0;
    }
}

} // namespace dusa
