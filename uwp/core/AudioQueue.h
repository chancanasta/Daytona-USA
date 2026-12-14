// Sound board output (FM + PCM float stereo blocks) -> 48 kHz stereo 16-bit for XAudio2.
// push() runs on the game thread, pull() on the audio thread. Output pacing is upstream's Vita
// AudioRate / StereoResampler (platform/vita/audio_rate.h, BSD-3, SDL-free). Music/effects volumes
// are applied inside the sound board (SoundBoard::set_volumes), so only the master volume is here.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace dusa {

class AudioQueue {
public:
    AudioQueue(double fmRate, double pcmRate, int outRate = 48000);
    ~AudioQueue();
    AudioQueue(const AudioQueue&) = delete;
    AudioQueue& operator=(const AudioQueue&) = delete;

    // Interleaved stereo float blocks as take_fm()/take_pcm() return them. master 0..1.
    void push(const std::vector<float>& fm, const std::vector<float>& pcm, float master);
    // Fills `frames` stereo frames: silence while the cushion builds and after an underrun.
    // Returns the frames that carried queued audio.
    size_t pull(int16_t* stereoOut, size_t frames);
    double queuedMs() const;   // output audio currently queued
    double ratio() const;      // current playback ratio (input frames per output frame, ~1)
    unsigned underruns() const;
    void reset();              // after pause/resume: drop everything and re-prime

private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

} // namespace dusa
