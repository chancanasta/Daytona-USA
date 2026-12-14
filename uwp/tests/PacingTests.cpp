#include "doctest.h"
#include "core/Pacing.h"

#include <cmath>

using namespace dusa;

TEST_CASE("pacing average matches the arcade rate on a 60 Hz display") {
    FrameClock c(60.0);
    uint64_t total = 0;
    int maxTick = 0;
    for (int i = 0; i <= 3600; ++i) {
        const int n = c.framesDue(uint64_t(double(i) * 1e9 / 60.0));
        total += uint64_t(n); maxTick = std::max(maxTick, n);
    }
    CHECK(std::llabs(int64_t(total) - 3451) <= 1);  // 60 s * 57.524 Hz
    CHECK(maxTick <= 1);
}

TEST_CASE("pacing never runs more than two frames per tick") {
    FrameClock c(60.0);
    c.framesDue(0);
    CHECK(c.framesDue(100'000'000) <= 2);         // a 100 ms hitch
}

TEST_CASE("pacing pause owes nothing and resume does not burst") {
    FrameClock c(60.0);
    c.framesDue(0);
    c.pause(1'000'000'000);
    CHECK(c.paused());
    CHECK(c.framesDue(6'000'000'000) == 0);       // five seconds paused: nothing owed
    c.resume(6'000'000'000);
    CHECK(c.framesDue(6'017'000'000) <= 1);
    CHECK(c.framesDue(6'034'000'000) <= 1);
}

TEST_CASE("scale rect original fit is 4:3 centred") {
    Rect r = scaleRect(496, 384, 1920, 1080, ScaleMode::Fit, 0);
    CHECK(r.x == doctest::Approx(240)); CHECK(r.y == doctest::Approx(0));
    CHECK(r.w == doctest::Approx(1440)); CHECK(r.h == doctest::Approx(1080));
}

TEST_CASE("scale rect for wide screen fills a 16:9 target") {
    Rect r = scaleRect(682, 384, 1920, 1080, ScaleMode::Fit, 16.0 / 9.0);
    CHECK(r.x == doctest::Approx(0)); CHECK(r.y == doctest::Approx(0));
    CHECK(r.w == doctest::Approx(1920)); CHECK(r.h == doctest::Approx(1080));
}

TEST_CASE("scale rect wide picture on a taller target letterboxes") {
    Rect r = scaleRect(682, 384, 1920, 1200, ScaleMode::Fit, 16.0 / 9.0);
    CHECK(r.w == doctest::Approx(1920)); CHECK(r.h == doctest::Approx(1080)); CHECK(r.y == doctest::Approx(60));
}

TEST_CASE("scale rect integer uses whole pixel multiples centred") {
    Rect r = scaleRect(496, 384, 1920, 1080, ScaleMode::Integer, 0);
    CHECK(r.w == doctest::Approx(992)); CHECK(r.h == doctest::Approx(768));
    CHECK(r.x == doctest::Approx(464)); CHECK(r.y == doctest::Approx(156));
}

TEST_CASE("scale rect integer never goes below 1x") {
    Rect r = scaleRect(496, 384, 400, 300, ScaleMode::Integer, 0);
    CHECK(r.w == doctest::Approx(496)); CHECK(r.h == doctest::Approx(384));
}

TEST_CASE("scale rect stretch fills the target") {
    Rect r = scaleRect(496, 384, 1920, 1080, ScaleMode::Stretch, 0);
    CHECK(r.x == 0); CHECK(r.y == 0); CHECK(r.w == 1920); CHECK(r.h == 1080);
}
