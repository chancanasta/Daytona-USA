// XAudio2 playback of an AudioQueue: three 10 ms buffers refilled from the queue's callback thread.
#pragma once

#include "core/AudioQueue.h"

#include <xaudio2.h>
#include <winrt/base.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace dusa {

class AudioOut final : public IXAudio2VoiceCallback {
public:
    bool start(AudioQueue* queue);   // 48 kHz stereo 16-bit
    void pause();                    // stops pulling; queued audio is kept
    void resume();
    void stop();
    uint64_t framesPlayed() const { return frames_; }
    int peak() const { return peak_; }            // largest |sample| pulled so far
    uint64_t silentBuffers() const { return silent_; }
    std::string silentRuns() const; // "startBuffer:count,..." of runs of buffers with no queued audio (first 16)

    // IXAudio2VoiceCallback
    void STDMETHODCALLTYPE OnVoiceProcessingPassStart(UINT32) override {}
    void STDMETHODCALLTYPE OnVoiceProcessingPassEnd() override {}
    void STDMETHODCALLTYPE OnStreamEnd() override {}
    void STDMETHODCALLTYPE OnBufferStart(void*) override {}
    void STDMETHODCALLTYPE OnBufferEnd(void* context) override;
    void STDMETHODCALLTYPE OnLoopEnd(void*) override {}
    void STDMETHODCALLTYPE OnVoiceError(void*, HRESULT) override {}

private:
    static constexpr int kBuffers = 3, kFrames = 480; // 10 ms each
    void submit(int index);

    winrt::com_ptr<IXAudio2> xa_;
    IXAudio2MasteringVoice* master_ = nullptr;
    IXAudio2SourceVoice* src_ = nullptr;
    AudioQueue* queue_ = nullptr;
    int16_t buf_[kBuffers][kFrames * 2] = {};
    std::atomic<uint64_t> frames_{0}, silent_{0};
    std::atomic<int> peak_{0};
    mutable std::mutex runsMu_;
    std::vector<std::pair<uint64_t, uint64_t>> runs_;
    uint64_t buffers_ = 0;
    bool inSilent_ = false;
};

} // namespace dusa
