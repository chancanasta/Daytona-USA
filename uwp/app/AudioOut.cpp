#include "app/AudioOut.h"

#include <algorithm>
#include <cstdlib>

#pragma comment(lib, "xaudio2.lib")

namespace dusa {

bool AudioOut::start(AudioQueue* queue) {
    queue_ = queue;
    if (FAILED(XAudio2Create(xa_.put(), 0, XAUDIO2_DEFAULT_PROCESSOR))) return false;
    if (FAILED(xa_->CreateMasteringVoice(&master_))) return false;
    WAVEFORMATEX fmt{};
    fmt.wFormatTag = WAVE_FORMAT_PCM; fmt.nChannels = 2; fmt.nSamplesPerSec = 48000;
    fmt.wBitsPerSample = 16; fmt.nBlockAlign = 4; fmt.nAvgBytesPerSec = 48000 * 4;
    if (FAILED(xa_->CreateSourceVoice(&src_, &fmt, 0, XAUDIO2_DEFAULT_FREQ_RATIO, this))) return false;
    for (int i = 0; i < kBuffers; ++i) submit(i);
    return SUCCEEDED(src_->Start(0));
}

void AudioOut::submit(int index) {
    const size_t got = queue_->pull(buf_[index], kFrames);
    int peak = peak_.load();
    for (int i = 0; i < kFrames * 2; ++i) peak = std::max(peak, std::abs(int(buf_[index][i])));
    peak_ = peak;
    if (got == 0) {
        ++silent_;
        std::lock_guard<std::mutex> l(runsMu_);
        if (!inSilent_) { if (runs_.size() < 16) runs_.push_back({buffers_, 0}); inSilent_ = true; }
        if (!runs_.empty() && inSilent_ && runs_.back().first + runs_.back().second == buffers_) ++runs_.back().second;
    } else inSilent_ = false;
    ++buffers_;
    frames_ += kFrames;
    XAUDIO2_BUFFER b{};
    b.AudioBytes = kFrames * 2 * sizeof(int16_t);
    b.pAudioData = reinterpret_cast<const BYTE*>(buf_[index]);
    b.pContext = reinterpret_cast<void*>(intptr_t(index));
    src_->SubmitSourceBuffer(&b);
}

std::string AudioOut::silentRuns() const {
    std::lock_guard<std::mutex> l(runsMu_);
    std::string s;
    for (auto& r : runs_) s += std::to_string(r.first) + ":" + std::to_string(r.second) + ",";
    return s;
}

void AudioOut::OnBufferEnd(void* context) { submit(int(reinterpret_cast<intptr_t>(context))); }

void AudioOut::pause() { if (src_) src_->Stop(0); }
void AudioOut::resume() { if (src_) src_->Start(0); }

void AudioOut::stop() {
    if (src_) { src_->Stop(0); src_->DestroyVoice(); src_ = nullptr; }
    if (master_) { master_->DestroyVoice(); master_ = nullptr; }
    xa_ = nullptr;
}

} // namespace dusa
