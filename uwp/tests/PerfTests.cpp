#include "doctest.h"
#include "core/Overlay.h"
#include "core/PerfMeter.h"

#include <string>

using namespace dusa;

TEST_CASE("perf meter reports the game's frame rate over the last second") {
    PerfMeter m;
    // 60 Hz display ticks, a game at 57.5 fps: 23 of every 24 ticks owe a frame
    double t = 0;
    for (int i = 0; i < 240; ++i, t += 1.0 / 60) m.tick(t, i % 24 == 0 ? 0 : 1, 6.0);
    const PerfStats s = m.stats(t);
    CHECK(s.fps == doctest::Approx(57.5).epsilon(0.02));
    CHECK(s.msAvg == doctest::Approx(6.0));
    CHECK(s.msWorst == doctest::Approx(6.0));
}

TEST_CASE("perf meter histogram counts display ticks by frames due, and forgets old ones") {
    PerfMeter m;
    double t = 0;
    for (int i = 0; i < 10; ++i, t += 1.0 / 60) m.tick(t, 2, 20.0); // a bad stretch: two frames every tick
    for (int i = 0; i < 90; ++i, t += 1.0 / 60) m.tick(t, 1, 5.0);  // then 1.5 s of steady play
    const PerfStats s = m.stats(t);
    CHECK(s.due[0] == 0);
    CHECK(s.due[2] == 0);          // the bad stretch is more than a second ago
    CHECK(s.due[1] > 55);
    CHECK(s.msWorst == doctest::Approx(5.0));
}

TEST_CASE("perf meter with no ticks yet reports zeros") {
    PerfMeter m;
    const PerfStats s = m.stats(5.0);
    CHECK(s.fps == 0);
    CHECK(s.msAvg == 0);
    CHECK(s.due[0] + s.due[1] + s.due[2] == 0);
}

TEST_CASE("hold toggle fires once after three seconds held, and again only after a release") {
    HoldToggle h(3.0);
    CHECK_FALSE(h.update(true, 10.0));
    CHECK_FALSE(h.update(true, 12.9));
    CHECK(h.update(true, 13.0));
    CHECK_FALSE(h.update(true, 14.0));   // still held: no repeat
    CHECK_FALSE(h.update(false, 14.5));
    CHECK_FALSE(h.update(true, 20.0));
    CHECK_FALSE(h.update(true, 22.0));
    CHECK(h.update(true, 23.1));
}

TEST_CASE("hold toggle restarts the count when the buttons are let go early") {
    HoldToggle h(3.0);
    CHECK_FALSE(h.update(true, 0.0));
    CHECK_FALSE(h.update(true, 2.0));
    CHECK_FALSE(h.update(false, 2.5));
    CHECK_FALSE(h.update(true, 3.0));
    CHECK_FALSE(h.update(true, 5.9));
    CHECK(h.update(true, 6.0));
}

TEST_CASE("overlay lines show the numbers a speed check needs") {
    PerfStats s{};
    s.fps = 57.51; s.msAvg = 8.26; s.msWorst = 12.9; s.due[0] = 3; s.due[1] = 55; s.due[2] = 2;
    s.queuedMs = 71.2; s.ratio = 1.0034; s.underruns = 2;
    const auto lines = overlayLines(s);
    REQUIRE(lines.size() >= 4);
    CHECK(lines[0] == "FPS 57.5");
    CHECK(lines[1] == "MS 8.3 MAX 12.9");
    CHECK(lines[2] == "DUE 0:3 1:55 2:2");
    CHECK(lines[3] == "AUDIO 71MS R1.003 UND 2");
}

TEST_CASE("overlay text renders glyph pixels, scaled, and leaves unknown characters blank") {
    const OverlayImage img = renderOverlay({"1", "~"}, 2);
    CHECK(img.w > 0);
    CHECK(img.h > 0);
    CHECK(img.px.size() == size_t(img.w) * size_t(img.h));
    // a '1' is three columns of five rows with a stem in the middle: at 2x the top-middle glyph pixel is set
    const int margin = 2; // pixels of padding round the text
    auto at = [&](int x, int y) { return img.px[size_t(y) * size_t(img.w) + size_t(x)]; };
    CHECK((at(margin + 2, margin) >> 24) != 0);     // stem, top row (column 1 of 3, scale 2)
    CHECK((at(margin, margin) >> 24) == 0x80);      // backing, not glyph: the top-left cell of a '1' is empty
    // second line is '~': unknown, so only backing
    const int line2 = margin + 6 * 2;               // the second line starts one glyph row plus a gap below the first, at scale 2
    bool anyGlyph = false;
    for (int y = line2; y < line2 + 10; ++y) for (int x = margin; x < margin + 6; ++x) anyGlyph |= (at(x, y) >> 24) == 0xff;
    CHECK_FALSE(anyGlyph);
}
