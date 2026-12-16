#include "doctest.h"
#include "core/PadCapture.h"
#include "core/RomMessages.h"
#include "core/SettingsMenu.h"

using namespace dusa;

namespace {
ImportResult invalid(std::vector<std::string> problems, RomStatus st = RomStatus::Incomplete) {
    ImportResult r;
    r.outcome = ImportOutcome::Invalid;
    r.report.status = st;
    r.report.problems = std::move(problems);
    return r;
}
}

// ---- rom messages ----
TEST_CASE("rom messages: no USB drive and not found use the fixed copy") {
    ImportResult none; none.outcome = ImportOutcome::NoUsb;
    CHECK(romErrorLines(none) == std::vector<std::string>{"Insert a USB drive with daytona.zip in its top folder."});
    ImportResult nf; nf.outcome = ImportOutcome::NotFound;
    CHECK(romErrorLines(nf) == std::vector<std::string>{"daytona.zip wasn't found in the top folder of the USB drive."});
}

TEST_CASE("rom messages: an unusable zip names its problems, at most six, then counts the rest") {
    auto two = romErrorLines(invalid({"epr-16722a.12: missing", "mpr-16730.2: wrong size"}));
    CHECK(two == std::vector<std::string>{"This daytona.zip can't be used:", "epr-16722a.12: missing", "mpr-16730.2: wrong size"});

    std::vector<std::string> nine;
    for (int i = 0; i < 9; ++i) nine.push_back("file" + std::to_string(i) + ": missing");
    auto many = romErrorLines(invalid(nine));
    REQUIRE(many.size() == 8);
    CHECK(many[0] == "This daytona.zip can't be used:");
    CHECK(many[6] == "file5: missing");
    CHECK(many[7] == "+3 more");

    std::vector<std::string> six(nine.begin(), nine.begin() + 6);
    CHECK(romErrorLines(invalid(six)).size() == 7); // header + 6, no "more" line
}

TEST_CASE("rom messages: a failed copy and a good import") {
    auto c = romErrorLines(invalid({}, RomStatus::CopyFailed));
    REQUIRE(c.size() == 1);
    CHECK(c[0] == "daytona.zip couldn't be copied. Check the USB drive and try again.");
    ImportResult ok; ok.outcome = ImportOutcome::Ok;
    CHECK(romErrorLines(ok).empty());
}

// ---- pad capture ----
TEST_CASE("pad capture reads the first thing pressed: buttons, then triggers, then stick directions") {
    PadState p; p.connected = true;
    CHECK(capturePad(p) == Pad::None);
    p.buttons = padBit(Pad::X);
    CHECK(capturePad(p) == Pad::X);
    p.buttons = 0; p.rt = 0.9f;
    CHECK(capturePad(p) == Pad::RT);
    p.rt = 0.3f;                    // a light touch is not a press
    CHECK(capturePad(p) == Pad::None);
    p.lx = -0.9f;
    CHECK(capturePad(p) == Pad::LStickL);
    p.lx = 0; p.ly = -0.8f;         // y is up-positive: negative is down
    CHECK(capturePad(p) == Pad::LStickD);
    p.ly = 0; p.rx = 0.8f;
    CHECK(capturePad(p) == Pad::RStickR);
}

TEST_CASE("pad capture ignores a disconnected pad and non-finite values") {
    PadState p; p.connected = false; p.buttons = padBit(Pad::A);
    CHECK(capturePad(p) == Pad::None);
    p.connected = true; p.buttons = 0; p.lx = std::numeric_limits<float>::quiet_NaN();
    CHECK(capturePad(p) == Pad::None);
}

TEST_CASE("pad labels are readable") {
    CHECK(padLabel(Pad::A) == "A");
    CHECK(padLabel(Pad::Start) == "MENU");
    CHECK(padLabel(Pad::View) == "VIEW");
    CHECK(padLabel(Pad::LStickL) == "LEFT STICK LEFT");
    CHECK(padLabel(Pad::Up) == "D-PAD UP");
    CHECK(padLabel(Pad::None) == "NOT SET");
}

TEST_CASE("binding capture waits for the buttons to be let go before it listens") {
    BindingCapture c;
    c.start(0.0);
    PadState p; p.connected = true; p.buttons = padBit(Pad::A);   // the A press that opened the prompt
    Pad got = Pad::None;
    CHECK(c.update(p, 0.1, got) == BindingCapture::Waiting);
    p.buttons = 0;
    CHECK(c.update(p, 0.2, got) == BindingCapture::Waiting);
    p.buttons = padBit(Pad::Y);
    CHECK(c.update(p, 0.3, got) == BindingCapture::Captured);
    CHECK(got == Pad::Y);
}

TEST_CASE("binding capture gives up after six seconds without a press") {
    BindingCapture c;
    c.start(10.0);
    PadState p; p.connected = true;
    Pad got = Pad::None;
    CHECK(c.update(p, 12.0, got) == BindingCapture::Waiting);
    CHECK(c.update(p, 16.1, got) == BindingCapture::TimedOut);
}

// ---- settings menu model ----
TEST_CASE("settings tabs are Display, Audio, Controls, with the items the design lists") {
    const auto tabs = settingsTabs();
    REQUIRE(tabs.size() == 3);
    CHECK(tabs[0].name == "Display");
    CHECK(tabs[1].name == "Audio");
    CHECK(tabs[2].name == "Controls");
    std::vector<std::string> d; for (auto& i : tabs[0].items) d.push_back(i.label);
    CHECK(d == std::vector<std::string>{"Aspect", "HUD at edges", "Stretch backdrop", "Scaling", "Smoothing", "CRT filter", "Draw distance"});
    std::vector<std::string> a; for (auto& i : tabs[1].items) a.push_back(i.label);
    CHECK(a == std::vector<std::string>{"Volume", "Music", "Effects"});
}

TEST_CASE("settings items change their value in steps and stay in range") {
    auto tabs = settingsTabs();
    Settings s = defaultSettings();
    auto& display = tabs[0].items;
    CHECK(display[0].text(s) == "Original (4:3)");
    display[0].adjust(s, +1); CHECK(s.aspect == Aspect::W16x10);
    display[0].adjust(s, +1); display[0].adjust(s, +1); CHECK(s.aspect == Aspect::W21x9);
    display[0].adjust(s, +1); CHECK(s.aspect == Aspect::Original);   // wraps
    display[0].adjust(s, -1); CHECK(s.aspect == Aspect::W21x9);

    for (int i = 0; i < 6; ++i) display[6].adjust(s, +1);
    CHECK(s.drawDistance == 2);                                       // clamped
    CHECK(display[6].text(s) == "Furthest");
    for (int i = 0; i < 9; ++i) display[6].adjust(s, -1);
    CHECK(s.drawDistance == -2);
    CHECK(display[6].text(s) == "Shortest");

    s.crt = false; display[5].adjust(s, +1); CHECK(s.crt);            // a toggle flips either way
    display[5].adjust(s, -1); CHECK_FALSE(s.crt);

    auto& audio = tabs[1].items;
    s.volume = 0.98f; audio[0].adjust(s, +1); CHECK(s.volume == doctest::Approx(1.0f));
    CHECK(audio[0].text(s) == "100%");
    s.music = 0.02f; audio[1].adjust(s, -1); CHECK(s.music == doctest::Approx(0.0f));
    CHECK(audio[1].text(s) == "0%");
}

TEST_CASE("controls tab lists every action's binding and can restore the control defaults only") {
    auto tabs = settingsTabs();
    Settings s = defaultSettings();
    auto& c = tabs[2].items;
    REQUIRE(c.size() >= size_t(Act::kCount) + 5);
    CHECK(c[0].label == "Steer left");
    CHECK(c[0].kind == ItemKind::Binding);
    CHECK(c[0].text(s) == "LEFT STICK LEFT");
    CHECK(c[0].act == Act::SteerLeft);

    s.bind[size_t(Act::Accelerate)] = Pad::A;
    s.deadzone = 0.3f; s.steerInvert = true; s.gamepadFix = false;
    s.aspect = Aspect::W16x9; s.volume = 0.1f;                         // not control settings
    const MenuItem* restore = nullptr;
    for (auto& i : c) if (i.kind == ItemKind::Action && i.label == "Restore defaults") restore = &i;
    REQUIRE(restore);
    restore->adjust(s, +1);
    const Settings d = defaultSettings();
    CHECK(s.bind[size_t(Act::Accelerate)] == d.bind[size_t(Act::Accelerate)]);
    CHECK(s.deadzone == doctest::Approx(d.deadzone));
    CHECK(s.steerInvert == d.steerInvert);
    CHECK(s.gamepadFix == d.gamepadFix);
    CHECK(s.aspect == Aspect::W16x9);                                  // display and audio left alone
    CHECK(s.volume == doctest::Approx(0.1f));
}

TEST_CASE("binding an action to a pad input takes it off whichever action had it") {
    Settings s = defaultSettings();
    s.bind[size_t(Act::View1)] = Pad::A;
    rebind(s, Act::Brake, Pad::A);
    CHECK(s.bind[size_t(Act::Brake)] == Pad::A);
    CHECK(s.bind[size_t(Act::View1)] == Pad::None);                    // no two actions share a button
}

TEST_CASE("Start and Pause can share a button, in either direction, but no other pair can") {
    Settings s = defaultSettings();
    CHECK(s.bind[size_t(Act::Start)] == Pad::Start);
    CHECK(s.bind[size_t(Act::Pause)] == Pad::Start);                   // the default: Pause is on Menu too
    rebind(s, Act::Start, Pad::X);                                     // Start moves; Pause stays on Menu
    CHECK(s.bind[size_t(Act::Pause)] == Pad::Start);
    CHECK(s.bind[size_t(Act::View3)] == Pad::None);                    // ... and X was taken from View 3
    rebind(s, Act::Pause, Pad::X);                                     // Pause onto Start's button: both keep it
    CHECK(s.bind[size_t(Act::Start)] == Pad::X);
    CHECK(s.bind[size_t(Act::Pause)] == Pad::X);
    rebind(s, Act::Coin, Pad::X);                                      // any other action takes it from both
    CHECK(s.bind[size_t(Act::Coin)] == Pad::X);
    CHECK(s.bind[size_t(Act::Start)] == Pad::None);
    CHECK(s.bind[size_t(Act::Pause)] == Pad::None);
}
