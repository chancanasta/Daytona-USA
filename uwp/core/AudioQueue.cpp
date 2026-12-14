#include "core/AudioQueue.h"

#include "audio_rate.h" // upstream platform/vita: vita::AudioRate, vita::StereoResampler (SDL-free)

#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>

namespace dusa {
namespace {
constexpr int kChunk = 512;            // output frames per step
constexpr int kMaxInput = kChunk * 2;  // input frames per step (ratio < 2)

// One sound-board stream converted to the output rate at a fixed ratio.
struct Stream {
    double ratio = 1.0;                // input frames per output frame
    vita::StereoResampler resampler;
    std::vector<float> pending;        // input not yet consumed (interleaved stereo)
    std::vector<float> queue;          // output-rate frames waiting for the audio thread

    void clear() { pending.clear(); queue.clear(); resampler.reset(); }
    size_t queuedFrames() const { return queue.size() / 2; }

    void feed(const std::vector<float>& in) {
        const size_t old = pending.size();
        pending.insert(pending.end(), in.begin(), in.end());
        for (size_t i = old; i < pending.size(); ++i)
            if (!std::isfinite(pending[i])) pending[i] = 0.f; // NaN/inf must never reach the int16 conversion
        const int inFrames = int(pending.size() / 2);
        int n = int(double(inFrames) / ratio);
        while (n > 0 && resampler.needed(n, ratio) > inFrames) --n;
        if (n <= 0) return;
        const size_t at = queue.size();
        queue.resize(at + size_t(n) * 2);
        const int used = resampler.run(pending.data(), inFrames, queue.data() + at, n, ratio);
        pending.erase(pending.begin(), pending.begin() + std::ptrdiff_t(used) * 2);
    }
    void take(float* dst, int frames, bool add) {
        const size_t n = size_t(frames) * 2;
        for (size_t i = 0; i < n; ++i) dst[i] = add ? dst[i] + queue[i] : queue[i];
        queue.erase(queue.begin(), queue.begin() + std::ptrdiff_t(n));
    }
};
} // namespace

struct AudioQueue::Impl {
    mutable std::mutex m;
    int outRate;
    Stream fm, pcm;
    vita::AudioRate rate;
    vita::StereoResampler resampler;
    bool buffering = true;
    unsigned underruns = 0;
    float master = 1.f;
    float pcmIn[kMaxInput * 2] = {}, fmIn[kMaxInput * 2] = {}, mixed[kChunk * 2] = {};

    void restart() { buffering = true; resampler.reset(); }
};

AudioQueue::AudioQueue(double fmRate, double pcmRate, int outRate) : p_(new Impl) {
    p_->outRate = outRate;
    p_->fm.ratio = fmRate / outRate;
    p_->pcm.ratio = pcmRate / outRate;
}
AudioQueue::~AudioQueue() = default;

void AudioQueue::push(const std::vector<float>& fm, const std::vector<float>& pcm, float master) {
    std::lock_guard<std::mutex> lock(p_->m);
    if (p_->pcm.queuedFrames() > size_t(p_->outRate / 4)) { // the producer ran ahead (over 250 ms): keep the newest
        p_->pcm.clear(); p_->fm.clear(); p_->restart();
    }
    p_->master = std::isfinite(master) ? std::clamp(master, 0.f, 1.f) : 0.f;
    p_->fm.feed(fm);
    p_->pcm.feed(pcm);
}

size_t AudioQueue::pull(int16_t* out, size_t frames) {
    std::lock_guard<std::mutex> lock(p_->m);
    Impl& s = *p_;
    std::memset(out, 0, frames * 2 * sizeof(int16_t));
    int queued = int(s.pcm.queuedFrames());
    if (s.buffering) {
        if (queued < vita::AudioRate::kPrimeFrames) return 0; // silence while the cushion builds up
        s.buffering = false;
        s.rate.reset(queued);
    }
    const double ratio = s.rate.update(queued);
    size_t done = 0;
    int left = int(frames);
    while (left > 0) {
        const int n = std::min(left, kChunk);
        const int need = s.resampler.needed(n, ratio);
        if (need > queued) { ++s.underruns; s.restart(); return done; } // underrun: the rest stays silent, then re-prime
        const int got = std::min(need, kMaxInput);
        if (got > 0) {
            s.pcm.take(s.pcmIn, got, false);
            const int fmFrames = std::min(got, int(s.fm.queuedFrames()));
            if (fmFrames > 0) {
                s.fm.take(s.fmIn, fmFrames, false);
                for (int i = 0; i < fmFrames * 2; ++i) s.pcmIn[i] += s.fmIn[i];
            }
        }
        queued -= got;
        s.resampler.run(s.pcmIn, got, s.mixed, n, ratio);
        for (int i = 0; i < n * 2; ++i) {
            float v = s.mixed[i] * s.master;
            if (!std::isfinite(v)) v = 0.f;
            out[done * 2 + size_t(i)] = int16_t(std::clamp(v, -1.f, 1.f) * 32767.f);
        }
        done += size_t(n);
        left -= n;
    }
    return done;
}

double AudioQueue::queuedMs() const {
    std::lock_guard<std::mutex> lock(p_->m);
    return double(p_->pcm.queuedFrames()) * 1000.0 / double(p_->outRate);
}
double AudioQueue::ratio() const { std::lock_guard<std::mutex> lock(p_->m); return p_->rate.ratio(); }
unsigned AudioQueue::underruns() const { std::lock_guard<std::mutex> lock(p_->m); return p_->underruns; }

void AudioQueue::reset() {
    std::lock_guard<std::mutex> lock(p_->m);
    p_->pcm.clear(); p_->fm.clear(); p_->restart();
}

} // namespace dusa
