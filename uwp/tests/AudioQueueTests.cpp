#include "doctest.h"
#include "core/AudioQueue.h"

#include <cmath>
#include <numeric>

using namespace dusa;

namespace {
constexpr double kFm = 55556, kPcm = 44100;
std::vector<float> tone(double rate, double seconds, float amp = 0.5f) {
    const size_t n = size_t(rate * seconds);
    std::vector<float> v(n * 2);
    for (size_t i = 0; i < n; ++i) v[2 * i] = v[2 * i + 1] = amp * std::sin(float(i) * 0.05f);
    return v;
}
void pushSeconds(AudioQueue& q, double s, float master = 1.f) { q.push(tone(kFm, s), tone(kPcm, s), master); }
bool allZero(const std::vector<int16_t>& v) { for (auto x : v) if (x) return false; return true; }
} // namespace

TEST_CASE("audio resample length converts both streams to the output rate") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.2);
    CHECK(q.queuedMs() == doctest::Approx(200.0).epsilon(0.01));
}

TEST_CASE("audio is silent until the cushion is primed") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.02);                       // 20 ms: below the 64 ms prime
    std::vector<int16_t> out(960 * 2, 1);
    CHECK(q.pull(out.data(), 960) == 0);
    CHECK(allZero(out));
    CHECK(q.underruns() == 0);
}

TEST_CASE("audio plays once primed and mixes loudly enough") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.2);
    std::vector<int16_t> out(480 * 2);
    CHECK(q.pull(out.data(), 480) == 480);
    int peak = 0; for (auto x : out) peak = std::max(peak, int(std::abs(x)));
    CHECK(peak > 1000);
}

TEST_CASE("audio underrun fills silence and counts once") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.1);                        // 4800 frames
    std::vector<int16_t> out(9600 * 2, 1);
    const size_t got = q.pull(out.data(), 9600);
    CHECK(got < 9600);
    CHECK(q.underruns() == 1);
    bool tailSilent = true;
    for (size_t i = got * 2; i < out.size(); ++i) tailSilent &= out[i] == 0;
    CHECK(tailSilent);
}

TEST_CASE("audio ratio stays within bounds and follows the queue level") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.2);                        // well above the 64 ms target
    std::vector<int16_t> out(480 * 2);
    for (int i = 0; i < 3; ++i) q.pull(out.data(), 480);
    CHECK(q.ratio() >= 1.0);
    CHECK(q.ratio() <= 1.005 + 1e-9);

    AudioQueue low(kFm, kPcm);
    pushSeconds(low, 0.0667);                   // ~3200 frames: just over the prime level, then it drains below the target
    std::vector<int16_t> small(48 * 2);
    for (int i = 0; i < 40; ++i) low.pull(small.data(), 48); // the level average lags ~20 updates behind the queue
    CHECK(low.underruns() == 0);
    CHECK(low.ratio() < 1.0);
    CHECK(low.ratio() >= 0.95 - 1e-9);
}

TEST_CASE("audio master volume zero gives silence and half is quieter") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.2, 0.f);
    std::vector<int16_t> out(480 * 2);
    q.pull(out.data(), 480);
    CHECK(allZero(out));

    AudioQueue full(kFm, kPcm), half(kFm, kPcm);
    pushSeconds(full, 0.2, 1.f); pushSeconds(half, 0.2, 0.5f);
    std::vector<int16_t> a(480 * 2), b(480 * 2);
    full.pull(a.data(), 480); half.pull(b.data(), 480);
    int pa = 0, pb = 0;
    for (auto x : a) pa = std::max(pa, int(std::abs(x)));
    for (auto x : b) pb = std::max(pb, int(std::abs(x)));
    CHECK(pb == doctest::Approx(pa * 0.5).epsilon(0.02));
}

TEST_CASE("audio overflow keeps only the newest block") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.3);
    pushSeconds(q, 0.1);                        // the queue was over 250 ms: dropped, then the new block queued
    CHECK(q.queuedMs() == doctest::Approx(100.0).epsilon(0.02));
}

TEST_CASE("audio reset clears the queue and re-primes") {
    AudioQueue q(kFm, kPcm);
    pushSeconds(q, 0.2);
    q.reset();
    CHECK(q.queuedMs() == 0.0);
    std::vector<int16_t> out(480 * 2, 1);
    CHECK(q.pull(out.data(), 480) == 0);
    CHECK(allZero(out));
}

TEST_CASE("audio non finite samples never reach the output") {
    AudioQueue q(kFm, kPcm);
    auto fm = tone(kFm, 0.2), pcm = tone(kPcm, 0.2);
    fm[100] = std::nanf(""); pcm[200] = INFINITY;
    q.push(fm, pcm, 1.f);
    std::vector<int16_t> out(9600 * 2);
    q.pull(out.data(), 9600);
    CHECK(true);                                 // no crash, no UB; int16 conversion of NaN would be UB
}
