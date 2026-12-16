#include "doctest.h"
#include "core/Settings.h"

using namespace dusa;

static Pad bound(const Settings& s, Act a) { return s.bind[size_t(a)]; }

TEST_CASE("settings defaults match constraints") {
    Settings s = defaultSettings();
    CHECK(bound(s, Act::Accelerate) == Pad::RT);
    CHECK(bound(s, Act::Brake) == Pad::LT);
    CHECK(bound(s, Act::GearDown) == Pad::LB);
    CHECK(bound(s, Act::GearUp) == Pad::RB);
    CHECK(bound(s, Act::View1) == Pad::A);
    CHECK(bound(s, Act::View2) == Pad::B);
    CHECK(bound(s, Act::View3) == Pad::X);
    CHECK(bound(s, Act::View4) == Pad::Y);
    CHECK(bound(s, Act::Start) == Pad::Start);
    CHECK(bound(s, Act::Pause) == Pad::Start);   // shares Menu with Start
    CHECK(bound(s, Act::SteerLeft) == Pad::LStickL);
    CHECK(bound(s, Act::SteerRight) == Pad::LStickR);
    CHECK(bound(s, Act::Coin) == Pad::View);
    CHECK(s.aspect == Aspect::Original);
    CHECK(s.scale == ScaleMode::Fit);
}

TEST_CASE("settings round trip") {
    Settings s = defaultSettings();
    s.aspect = Aspect::W21x9; s.hudEdges = true; s.stretchBackdrop = true; s.scale = ScaleMode::Integer;
    s.smoothing = false; s.crt = true; s.drawDistance = -2; s.volume = 0.25f; s.music = 0.5f; s.effects = 0.75f;
    s.deadzone = 0.2f; s.stickRange = 0.8f; s.stickExpo = 1.5f; s.gamepadFix = false; s.steerInvert = true;
    s.bind[size_t(Act::Accelerate)] = Pad::A;
    s.bind[size_t(Act::Coin)] = Pad::RStickL;
    CHECK(readSettings(writeSettings(s)) == s);
}

TEST_CASE("settings corrupt ini gives defaults") {
    CHECK(readSettings(std::string_view("\x01garbage==\n==")) == defaultSettings());
    CHECK(readSettings("") == defaultSettings());
}

TEST_CASE("settings clamps out of range values") {
    Settings s = readSettings("volume=3\ndrawDistance=9\ndeadzone=-1\nstickExpo=99\n");
    CHECK(s.volume == 1.0f);
    CHECK(s.drawDistance == 2);
    CHECK(s.deadzone == 0.0f);
    CHECK(s.stickExpo == 4.0f);
}

TEST_CASE("settings unknown keys ignored and missing keys default") {
    Settings s = readSettings("volume=0.4\nfuture=1\n");
    CHECK(s.volume == doctest::Approx(0.4f));
    Settings d = defaultSettings();
    s.volume = d.volume;
    CHECK(s == d);
}

TEST_CASE("settings bad values fall back to the default for that key") {
    Settings s = readSettings("volume=loud\naspect=7:3\nscale=sideways\nbind.accelerate=banana\n");
    Settings d = defaultSettings();
    CHECK(s == d);
}

TEST_CASE("settings aspect ratios") {
    CHECK(aspectRatio(Aspect::Original) == 0.0);
    CHECK(aspectRatio(Aspect::W16x9) == doctest::Approx(16.0 / 9.0));
    CHECK(aspectRatio(Aspect::W16x10) == doctest::Approx(1.6));
    CHECK(aspectRatio(Aspect::W21x9) == doctest::Approx(21.0 / 9.0));
}
