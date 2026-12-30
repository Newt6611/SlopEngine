#pragma once

#include "engine/audio/audio_bus.h"

#include <string>

namespace slop {

struct AudioClip;

struct AudioSource {
    const AudioClip* Clip = nullptr;
    float Volume = 1.0f;
    float Pitch = 1.0f;
    float Pan = 0.0f;
    bool Loop = false;
    bool PlayOnAwake = false;
    AudioBus Bus = AudioBus::SFX;
};

// Emit on an entity with AudioSource. Play resumes a paused source.
struct PlayAudio {};
struct PauseAudio {};
struct StopAudio {};

// One-shots can originate from any entity, even without an AudioSource.
struct PlayAudioCue {
    std::string Cue;
};

} // namespace slop
