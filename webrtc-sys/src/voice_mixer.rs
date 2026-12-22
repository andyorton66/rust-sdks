// wafl: per-voice processing in the WebRTC playout mixer (not part of upstream webrtc-sys).

use std::sync::OnceLock;

#[cxx::bridge(namespace = "livekit_ffi")]
pub mod ffi {
    extern "Rust" {
        fn voice_mixer_on_voice(ssrc: u32, sample_rate: i32, channels: usize, samples: &mut [i16]);
        fn voice_mixer_on_mix(sample_rate: i32, channels: usize, samples: &[i16]);
        fn voice_mixer_on_removed(ssrc: u32);
    }

    unsafe extern "C++" {
        include!("livekit/voice_mixer.h");
    }
}

/// Called from the playout thread every 10 ms: must not block, allocate much or panic (a panic crossing
/// into C++ aborts the process).
pub trait VoiceTap: Send + Sync {
    /// 10 ms of one received voice (interleaved), before mixing. May be changed in place.
    fn voice(&self, ssrc: u32, sample_rate: i32, channels: usize, samples: &mut [i16]);
    /// 10 ms of the finished mix: what goes to the output device.
    fn mixed(&self, sample_rate: i32, channels: usize, samples: &[i16]);
    /// The voice left the mix (its track is gone or playout stopped).
    fn removed(&self, ssrc: u32);
}

static TAP: OnceLock<Box<dyn VoiceTap>> = OnceLock::new();

/// Set the processing once per process. Returns false if it was already set.
pub fn set_voice_tap(tap: Box<dyn VoiceTap>) -> bool {
    TAP.set(tap).is_ok()
}

fn voice_mixer_on_voice(ssrc: u32, sample_rate: i32, channels: usize, samples: &mut [i16]) {
    if let Some(tap) = TAP.get() {
        tap.voice(ssrc, sample_rate, channels, samples);
    }
}

fn voice_mixer_on_mix(sample_rate: i32, channels: usize, samples: &[i16]) {
    if let Some(tap) = TAP.get() {
        tap.mixed(sample_rate, channels, samples);
    }
}

fn voice_mixer_on_removed(ssrc: u32) {
    if let Some(tap) = TAP.get() {
        tap.removed(ssrc);
    }
}
