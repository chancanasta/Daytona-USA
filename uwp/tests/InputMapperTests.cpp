#include "doctest.h"
#include "core/InputMapper.h"

#include <cmath>
#include <limits>

using namespace dusa;

namespace {
PadState pad(uint64_t id = 1, double active = 0) { PadState p; p.id = id; p.connected = true; p.lastActive = active; return p; }
WheelState wheel(uint64_t id = 100, double active = 0) { WheelState w; w.id = id; w.connected = true; w.lastActive = active; return w; }
Settings direct() { Settings s = defaultSettings(); s.gamepadFix = false; return s; } // plain direct stick mapping
MapResult one(InputMapper& m, const PadState& p, double now = 0) { return m.map({p}, {}, now); }
} // namespace

TEST_CASE("input steer centre and lock") {
    InputMapper m(direct());
    PadState p = pad();
    CHECK(one(m, p).in.steer == 0x80);
    p.lx = 1;  CHECK(one(m, p).in.steer == 0xe0);
    p.lx = -1; CHECK(one(m, p).in.steer == 0x20);
}

TEST_CASE("input pedals map triggers to ADC range") {
    InputMapper m(direct());
    PadState p = pad();
    MapResult r = one(m, p);
    CHECK(r.in.accel == 0x20); CHECK(r.in.brake == 0x20);
    p.rt = 1; p.lt = 1;
    r = one(m, p);
    CHECK(r.in.accel == 0xe0); CHECK(r.in.brake == 0xe0);
}

TEST_CASE("input deadzone is applied and the rest rescaled") {
    Settings s = direct(); s.deadzone = 0.1f;
    InputMapper m(s);
    PadState p = pad();
    p.lx = 0.05f; CHECK(one(m, p).in.steer == 0x80);
    p.lx = 0.55f; CHECK(one(m, p).in.steer == 0xb0); // (0.55-0.1)/0.9 = 0.5 -> 0x80 + 0.5*0x60
    p.lx = 1.0f;  CHECK(one(m, p).in.steer == 0xe0); // full travel still reaches full lock
}

TEST_CASE("input steer invert") {
    Settings s = direct(); s.steerInvert = true;
    InputMapper m(s);
    PadState p = pad(); p.lx = 1;
    CHECK(one(m, p).in.steer == 0x20);
}

TEST_CASE("input gamepad fix eases to full lock instead of jumping") {
    InputMapper m(defaultSettings()); // gamepadFix on
    PadState p = pad(); p.lx = 1;
    CHECK(one(m, p).in.steer < 0xe0);
    MapResult r;
    for (int i = 0; i < 80; ++i) r = one(m, p);
    CHECK(r.in.steer == 0xe0);
    p.lx = 0;
    for (int i = 0; i < 80; ++i) r = one(m, p);
    CHECK(r.in.steer == 0x80);
}

TEST_CASE("input view buttons are active low on the right ports") {
    InputMapper m(direct());
    PadState p = pad();
    CHECK(one(m, p).in.in0 == 0xff);
    p.buttons = padBit(Pad::A); CHECK((one(m, p).in.in0 & 0x20) == 0);
    p.buttons = padBit(Pad::B); CHECK((one(m, p).in.in0 & 0x40) == 0);
    p.buttons = padBit(Pad::X); CHECK((one(m, p).in.in0 & 0x80) == 0);
    p.buttons = padBit(Pad::Y); MapResult r = one(m, p);
    CHECK((r.in.in1 & 0x01) == 0);
    CHECK(r.in.in0 == 0xff);
}

TEST_CASE("input start clears in0 bit 0x10") {
    InputMapper m(direct());
    PadState p = pad(); p.buttons = padBit(Pad::Start);
    CHECK((one(m, p).in.in0 & 0x10) == 0);
}

TEST_CASE("input gears shift on the press and clamp 1 to 4") {
    InputMapper m(direct());
    PadState p = pad();
    CHECK(one(m, p).gear == 1);
    CHECK((one(m, p).in.in1 & 0x70) == (2 << 4));      // MAME daytona_gearbox_r: gear 1
    for (int i = 0; i < 2; ++i) { p.buttons = padBit(Pad::RB); one(m, p); p.buttons = 0; one(m, p); }
    MapResult r = one(m, p);
    CHECK(r.gear == 3);
    CHECK((r.in.in1 & 0x70) == (6 << 4));              // gear 3
    p.buttons = padBit(Pad::RB); for (int i = 0; i < 5; ++i) { one(m, p); }
    p.buttons = 0; one(m, p);
    for (int i = 0; i < 10; ++i) { p.buttons = padBit(Pad::RB); one(m, p); p.buttons = 0; one(m, p); }
    r = one(m, p);
    CHECK(r.gear == 4);
    CHECK((r.in.in1 & 0x70) == (5 << 4));              // gear 4
    for (int i = 0; i < 10; ++i) { p.buttons = padBit(Pad::LB); one(m, p); p.buttons = 0; one(m, p); }
    CHECK(one(m, p).gear == 1);
    CHECK((one(m, p).in.in1 & 0x8f) == (0x8f & 0x8f));  // bits outside the gearbox untouched
}

TEST_CASE("input a held shift button shifts once") {
    InputMapper m(direct());
    PadState p = pad(); p.buttons = padBit(Pad::RB);
    for (int i = 0; i < 30; ++i) one(m, p);
    CHECK(one(m, p).gear == 2);
}

TEST_CASE("input device selection wheel beats pads and newest pad wins") {
    InputMapper m(direct());
    PadState a = pad(1, 1.0), b = pad(2, 2.0);
    a.rt = 1; b.rt = 0;
    MapResult r = m.map({a, b}, {}, 3.0);
    CHECK(r.in.accel == 0x20);                  // pad 2 (newest) is active, not summed with pad 1
    WheelState w = wheel(100, 0.5); w.throttle = 0.5f; w.wheel = -1;
    r = m.map({a, b}, {w}, 3.0);
    CHECK(r.in.steer == 0x20);                  // the wheel wins
    CHECK(r.in.accel == uint8_t(std::lround(0x20 + 0.5 * 0xc0)));
}

TEST_CASE("input wheel direct steering pedals and shifter") {
    InputMapper m(direct());
    WheelState w = wheel(); w.wheel = 1; w.brake = 1;
    MapResult r = m.map({}, {w}, 0);
    CHECK(r.in.steer == 0xe0); CHECK(r.in.brake == 0xe0); CHECK(r.in.accel == 0x20);
    w.shiftUp = true; r = m.map({}, {w}, 0.1);
    CHECK(r.gear == 2);
    r = m.map({}, {w}, 0.2);                    // held: no second shift
    CHECK(r.gear == 2);
}

TEST_CASE("input disconnect requests pause once") {
    InputMapper m(direct());
    PadState p = pad();
    CHECK_FALSE(one(m, p).pause);
    p.connected = false;
    CHECK(one(m, p).pause);
    CHECK_FALSE(one(m, p).pause);
    CHECK_FALSE(m.map({}, {}, 1).pause);
}

TEST_CASE("input a second pad keeping the game going does not pause") {
    InputMapper m(direct());
    PadState a = pad(1, 1.0), b = pad(2, 0.0);
    CHECK_FALSE(m.map({a, b}, {}, 1.0).pause);
    a.connected = false;                         // the active pad leaves, but another remains
    CHECK(m.map({a, b}, {}, 2.0).pause);         // still a pause: the player lost their controller
}

TEST_CASE("input View pauses once when it is released") {
    InputMapper m(direct());
    PadState p = pad();
    CHECK_FALSE(one(m, p).pause);
    p.buttons = padBit(Pad::View);
    CHECK_FALSE(one(m, p).pause);               // still held: the player may be about to press Menu for the coin chord
    CHECK_FALSE(one(m, p).pause);
    p.buttons = 0;
    CHECK(one(m, p).pause);
    CHECK_FALSE(one(m, p).pause);
    p.buttons = padBit(Pad::View); one(m, p);
    p.buttons = 0;
    CHECK(one(m, p).pause);
}

TEST_CASE("input View then Menu in either order is the coin chord and never pauses") {
    InputMapper m(direct());
    PadState p = pad();
    p.buttons = padBit(Pad::View);                                   // View first ...
    CHECK_FALSE(one(m, p, 0.00).pause);
    p.buttons = padBit(Pad::View) | padBit(Pad::Start);              // ... then Menu 50 ms later
    CHECK_FALSE(one(m, p, 0.05).pause);
    int low = 0;
    for (int i = 0; i < 8; ++i) low += (one(m, p, 1.1 + i * 0.016).in.in0 & 0x01) == 0;
    CHECK(low == 3);                                                 // the coin went in
    p.buttons = padBit(Pad::Start);                                  // View released first
    CHECK_FALSE(one(m, p, 1.5).pause);
    p.buttons = 0;
    CHECK_FALSE(one(m, p, 1.6).pause);
}

TEST_CASE("input after rebaseline a controller swapped during the pause menu does not pause again") {
    InputMapper m(direct());
    PadState a = pad(1);
    a.buttons = padBit(Pad::View); one(m, a, 0);
    a.buttons = 0;
    CHECK(one(m, a, 0.1).pause);                 // View opens the pause menu; the mapper last saw pad 1
    m.rebaseline();                              // ... the player swaps to pad 2 in the menu and resumes
    PadState b = pad(2);
    CHECK_FALSE(m.map({b}, {}, 2).pause);        // pad 1 is gone, but that is not news any more
    CHECK_FALSE(m.map({b}, {}, 3).pause);
    b.connected = false;
    CHECK(m.map({b}, {}, 4).pause);              // a later loss is still noticed
}

TEST_CASE("input buttons held when the game resumes are ignored until released") {
    InputMapper m(direct());
    PadState p = pad(); p.buttons = padBit(Pad::A);   // A picked RESUME and is still down
    m.rebaseline();
    CHECK((one(m, p, 0).in.in0 & 0x20) != 0);         // View 1 is NOT pressed
    CHECK((one(m, p, 0.1).in.in0 & 0x20) != 0);
    p.buttons = 0; one(m, p, 0.2);
    p.buttons = padBit(Pad::A);
    CHECK((one(m, p, 0.3).in.in0 & 0x20) == 0);       // a fresh press works
}

TEST_CASE("input analog controls keep working while held buttons are ignored") {
    InputMapper m(direct());
    PadState p = pad(); p.buttons = padBit(Pad::B); p.rt = 1;
    m.rebaseline();
    CHECK(one(m, p, 0).in.accel == 0xe0);
}

TEST_CASE("input with a wheel connected the pad still starts, coins and pauses") {
    InputMapper m(direct());
    PadState p = pad(1, 1.0);
    WheelState w = wheel(100, 2.0);
    p.buttons = padBit(Pad::Start);
    CHECK((m.map({p}, {w}, 0).in.in0 & 0x10) == 0);   // Start from the pad
    p.buttons = padBit(Pad::View); m.map({p}, {w}, 0.1);
    p.buttons = 0;
    CHECK(m.map({p}, {w}, 0.2).pause);                // Pause from the pad
    PadState q = pad(1, 1.0); q.buttons = padBit(Pad::A);
    CHECK((m.map({q}, {w}, 0.3).in.in0 & 0x20) != 0); // but pad A is not a View button while a wheel is the driving device
}

TEST_CASE("input Start plus View held for one second inserts a coin") {
    InputMapper m(direct());
    PadState p = pad(); p.buttons = padBit(Pad::Start) | padBit(Pad::View);
    CHECK_FALSE(one(m, p, 0.0).pause);          // the chord does not open the pause overlay
    CHECK((one(m, p, 0.5).in.in0 & 0x01) != 0); // not yet
    int low = 0;
    for (int i = 0; i < 6; ++i) low += (one(m, p, 1.0 + i * 0.016).in.in0 & 0x01) == 0;
    CHECK(low == 3);                             // a three-frame coin pulse
    for (int i = 0; i < 200; ++i) CHECK((one(m, p, 1.2 + i * 0.016).in.in0 & 0x01) != 0); // no repeat while held
    p.buttons = 0; one(m, p, 10);
    p.buttons = padBit(Pad::Start) | padBit(Pad::View);
    one(m, p, 11.0);
    CHECK((one(m, p, 12.0).in.in0 & 0x01) == 0); // a new hold pulses again
}

TEST_CASE("input a bound coin button inserts a coin directly") {
    Settings s = direct(); s.bind[size_t(Act::Coin)] = Pad::Up;
    InputMapper m(s);
    PadState p = pad(); p.buttons = padBit(Pad::Up);
    CHECK((one(m, p).in.in0 & 0x01) == 0);
}

TEST_CASE("input non finite stick values are treated as centred") {
    InputMapper m(direct());
    PadState p = pad(); p.lx = std::numeric_limits<float>::quiet_NaN(); p.rt = std::numeric_limits<float>::infinity();
    MapResult r = one(m, p);
    CHECK(r.in.steer == 0x80);
    CHECK(r.in.accel == 0x20);
}

TEST_CASE("input remapped action follows the binding") {
    Settings s = direct(); s.bind[size_t(Act::Accelerate)] = Pad::A;
    InputMapper m(s);
    PadState p = pad(); p.buttons = padBit(Pad::A);
    CHECK(one(m, p).in.accel == 0xe0);
}
