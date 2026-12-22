// wafl: per-voice processing in the WebRTC playout mixer (not part of upstream webrtc-sys).
#include "livekit/voice_mixer.h"

#include <utility>

#include "api/audio/audio_frame.h"
#include "api/make_ref_counted.h"
#include "modules/audio_mixer/audio_mixer_impl.h"
#include "rust/cxx.h"
#include "webrtc-sys/src/voice_mixer.rs.h"

namespace livekit_ffi {

class VoiceMixer::Tap : public webrtc::AudioMixer::Source {
 public:
  explicit Tap(Source* source) : source_(source) {}

  AudioFrameInfo GetAudioFrameWithInfo(int sample_rate_hz, webrtc::AudioFrame* frame) override {
    const AudioFrameInfo info = source_->GetAudioFrameWithInfo(sample_rate_hz, frame);
    // A muted frame has no samples of its own (data() is a shared block of zeros): nothing to process.
    if (info == AudioFrameInfo::kNormal && !frame->muted()) {
      rust::Slice<int16_t> samples(frame->mutable_data(), frame->samples_per_channel() * frame->num_channels());
      voice_mixer_on_voice(static_cast<uint32_t>(source_->Ssrc()), frame->sample_rate_hz(), frame->num_channels(), samples);
    }
    return info;
  }

  int Ssrc() const override { return source_->Ssrc(); }
  int PreferredSampleRate() const override { return source_->PreferredSampleRate(); }

 private:
  Source* const source_;
};

VoiceMixer::VoiceMixer() : inner_(webrtc::AudioMixerImpl::Create()) {}
VoiceMixer::~VoiceMixer() = default;

bool VoiceMixer::AddSource(Source* source) {
  webrtc::MutexLock lock(&mutex_);
  auto tap = std::make_unique<Tap>(source);
  if (!inner_->AddSource(tap.get())) {
    return false;
  }
  taps_[source] = std::move(tap);
  return true;
}

void VoiceMixer::RemoveSource(Source* source) {
  webrtc::MutexLock lock(&mutex_);
  auto it = taps_.find(source);
  if (it == taps_.end()) {
    return;
  }
  // Waits for a Mix() in progress, so the tap is not in use when it is destroyed.
  inner_->RemoveSource(it->second.get());
  voice_mixer_on_removed(static_cast<uint32_t>(source->Ssrc()));
  taps_.erase(it);
}

void VoiceMixer::Mix(size_t number_of_channels, webrtc::AudioFrame* frame) {
  inner_->Mix(number_of_channels, frame);
  rust::Slice<const int16_t> samples(frame->data(), frame->samples_per_channel() * frame->num_channels());
  voice_mixer_on_mix(frame->sample_rate_hz(), frame->num_channels(), samples);
}

webrtc::scoped_refptr<webrtc::AudioMixer> create_voice_mixer() {
  return webrtc::make_ref_counted<VoiceMixer>();
}

}  // namespace livekit_ffi
