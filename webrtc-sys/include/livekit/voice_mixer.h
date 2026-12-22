// wafl: per-voice processing in the WebRTC playout mixer (not part of upstream webrtc-sys).
#pragma once

#include <memory>
#include <unordered_map>

#include "api/audio/audio_mixer.h"
#include "api/scoped_refptr.h"
#include "rtc_base/synchronization/mutex.h"
#include "rtc_base/thread_annotations.h"

namespace livekit_ffi {

// webrtc::AudioMixer that hands every received voice to Rust (voice_mixer.rs) right before mixing, in place,
// and the finished mix right after. The mixing itself is still webrtc::AudioMixerImpl. This is the extension
// point WebRTC offers for it (PeerConnectionFactoryDependencies::audio_mixer): the frame belongs to the mixer,
// so it may be changed, and no extra buffering is added.
class VoiceMixer : public webrtc::AudioMixer {
 public:
  VoiceMixer();
  ~VoiceMixer() override;

  bool AddSource(Source* source) override;
  void RemoveSource(Source* source) override;
  void Mix(size_t number_of_channels, webrtc::AudioFrame* frame) override;

 private:
  class Tap;

  webrtc::scoped_refptr<webrtc::AudioMixer> inner_;
  webrtc::Mutex mutex_;
  std::unordered_map<Source*, std::unique_ptr<Tap>> taps_ RTC_GUARDED_BY(mutex_);
};

webrtc::scoped_refptr<webrtc::AudioMixer> create_voice_mixer();

}  // namespace livekit_ffi
