#include "core/SettingsMenu.h"

#include "core/PadCapture.h"

#include <algorithm>
#include <cmath>

namespace dusa {
namespace {

std::string percent(float v) { return std::to_string(int(std::lround(v * 100.f))) + "%"; }
float stepped(float v, float step, int dir, float lo, float hi) {
    v = std::clamp(v + step * float(dir), lo, hi);
    return std::round(v * 100.f) / 100.f;   // no drift from repeated 0.05 steps
}

template <typename E> E cycle(E v, int dir, int count) { return E((int(v) + dir + count) % count); }

MenuItem choice(std::string label, std::function<std::string(const Settings&)> text, std::function<void(Settings&, int)> adjust) {
    return {std::move(label), ItemKind::Choice, Act::kCount, std::move(text), std::move(adjust)};
}
MenuItem toggle(std::string label, bool Settings::*field) {
    return {std::move(label), ItemKind::Toggle, Act::kCount, [field](const Settings& s) { return std::string(s.*field ? "On" : "Off"); },
            [field](Settings& s, int) { s.*field = !(s.*field); }};
}
MenuItem slider(std::string label, float Settings::*field, float step, float lo, float hi, std::function<std::string(float)> fmt = percent) {
    return {std::move(label), ItemKind::Slider, Act::kCount, [field, fmt](const Settings& s) { return fmt(s.*field); },
            [=](Settings& s, int dir) { s.*field = stepped(s.*field, step, dir, lo, hi); }};
}

const char* actLabel(Act a) {
    switch (a) {
        case Act::SteerLeft: return "Steer left";
        case Act::SteerRight: return "Steer right";
        case Act::Accelerate: return "Accelerator";
        case Act::Brake: return "Brake";
        case Act::GearUp: return "Gear up";
        case Act::GearDown: return "Gear down";
        case Act::View1: return "View 1";
        case Act::View2: return "View 2";
        case Act::View3: return "View 3";
        case Act::View4: return "View 4";
        case Act::Start: return "Start";
        case Act::Coin: return "Insert coin";
        case Act::Pause: return "Pause";
        default: return "";
    }
}

void restoreControls(Settings& s) {
    const Settings d = defaultSettings();
    s.bind = d.bind;
    s.deadzone = d.deadzone;
    s.stickRange = d.stickRange;
    s.stickExpo = d.stickExpo;
    s.gamepadFix = d.gamepadFix;
    s.steerInvert = d.steerInvert;
}

} // namespace

void rebind(Settings& s, Act act, Pad pad) {
    // Start and Pause may share a button (Pause is the default on Menu, alongside Start); every other pairing is exclusive.
    auto startOrPause = [](size_t a) { return a == size_t(Act::Start) || a == size_t(Act::Pause); };
    if (pad != Pad::None)
        for (size_t i = 0; i < size_t(Act::kCount); ++i)
            if (s.bind[i] == pad && !(startOrPause(i) && startOrPause(size_t(act)))) s.bind[i] = Pad::None;
    s.bind[size_t(act)] = pad;
}

std::vector<MenuTab> settingsTabs() {
    static const char* aspects[] = {"Original (4:3)", "16:10", "16:9", "21:9"};
    static const char* scales[] = {"Fit", "Whole pixels", "Stretch"};
    MenuTab display{"Display", {}};
    display.items.push_back(choice("Aspect", [](const Settings& s) { return std::string(aspects[size_t(s.aspect)]); },
                                   [](Settings& s, int d) { s.aspect = cycle(s.aspect, d, 4); }));
    display.items.push_back(toggle("HUD at edges", &Settings::hudEdges));
    display.items.push_back(toggle("Stretch backdrop", &Settings::stretchBackdrop));
    display.items.push_back(choice("Scaling", [](const Settings& s) { return std::string(scales[size_t(s.scale)]); },
                                   [](Settings& s, int d) { s.scale = cycle(s.scale, d, 3); }));
    display.items.push_back(toggle("Smoothing", &Settings::smoothing));
    display.items.push_back(toggle("CRT filter", &Settings::crt));
    display.items.push_back(choice("Draw distance",
        [](const Settings& s) {
            static const char* names[] = {"Shortest", "Shorter", "Default", "Further", "Furthest"};
            return std::string(names[std::clamp(s.drawDistance, -2, 2) + 2]);
        },
        [](Settings& s, int d) { s.drawDistance = std::clamp(s.drawDistance + d, -2, 2); }));

    MenuTab audio{"Audio", {}};
    audio.items.push_back(slider("Volume", &Settings::volume, 0.05f, 0.f, 1.f));
    audio.items.push_back(slider("Music", &Settings::music, 0.05f, 0.f, 1.f));
    audio.items.push_back(slider("Effects", &Settings::effects, 0.05f, 0.f, 1.f));

    MenuTab controls{"Controls", {}};
    for (size_t i = 0; i < size_t(Act::kCount); ++i) {
        const Act a = Act(i);
        controls.items.push_back({actLabel(a), ItemKind::Binding, a, [a](const Settings& s) { return padLabel(s.bind[size_t(a)]); },
                                  [](Settings&, int) {}});
    }
    controls.items.push_back(slider("Dead zone", &Settings::deadzone, 0.01f, 0.f, 0.5f));
    controls.items.push_back(slider("Steering response", &Settings::stickExpo, 0.2f, 1.f, 4.f,
                                    [](float v) { char b[16]; std::snprintf(b, sizeof b, "%.1f", v); return std::string(b); }));
    controls.items.push_back(toggle("Gamepad steering fix", &Settings::gamepadFix));
    controls.items.push_back(toggle("Invert steering", &Settings::steerInvert));
    controls.items.push_back({"Restore defaults", ItemKind::Action, Act::kCount, [](const Settings&) { return std::string(); },
                              [](Settings& s, int) { restoreControls(s); }});
    return {std::move(display), std::move(audio), std::move(controls)};
}

} // namespace dusa
