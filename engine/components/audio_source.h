#pragma once

namespace slop {

struct AudioClip;

struct AudioSource {
    const AudioClip* Clip = nullptr;
    float Volume = 1.0f;
    float Pitch = 1.0f;
    float Pan = 0.0f;
    bool Loop = false;
    bool PlayOnAwake = false;
};

// Emit on an entity with AudioSource. Play resumes a paused source.
struct PlayAudio {};
struct PauseAudio {};
struct StopAudio {};

} // namespace slop
