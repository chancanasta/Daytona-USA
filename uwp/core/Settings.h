// User settings: a plain key=value file (settings.ini) in the app's local folder. Never throws on bad input.
#pragma once

#include <array>
#include <string>
#include <string_view>

namespace dusa {

enum class Aspect { Original, W16x10, W16x9, W21x9 };
enum class ScaleMode { Fit, Integer, Stretch };
enum class Act { SteerLeft, SteerRight, Accelerate, Brake, GearUp, GearDown, View1, View2, View3, View4, Start, Coin, Pause, kCount };
enum class Pad { A, B, X, Y, LB, RB, LT, RT, Start, View, Up, Down, Left, Right,
                 LStickL, LStickR, LStickU, LStickD, RStickL, RStickR, None, kCount };

struct Settings {
    Aspect aspect = Aspect::Original;
    bool hudEdges = false;
    bool stretchBackdrop = false;
    ScaleMode scale = ScaleMode::Fit;
    bool smoothing = true;
    bool crt = false;
    int drawDistance = 0;                 // -2..2
    float volume = 0.8f, music = 1.0f, effects = 1.0f; // 0..1
    float deadzone = 0.08f;               // 0..0.5
    float stickRange = 0.6f;              // 0.1..1
    float stickExpo = 2.6f;               // 1..4
    bool gamepadFix = true;
    bool steerInvert = false;
    std::array<Pad, size_t(Act::kCount)> bind{};

    bool operator==(const Settings&) const = default;
};

Settings defaultSettings();
Settings readSettings(std::string_view ini);  // unknown keys ignored, bad values -> default, out of range -> clamped
std::string writeSettings(const Settings&);
double aspectRatio(Aspect);                    // Original -> 0 (upstream convention); else width/height

} // namespace dusa
